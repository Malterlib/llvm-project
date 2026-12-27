//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CastAwayConstCheck.h"
#include "../utils/OptionsUtils.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "FlowRules.h"
#include "NamingUtils.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecordLayout.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/SaveAndRestore.h"
#include "llvm/Support/raw_ostream.h"

#include "CastAwayConstClassifier.h"
#include "clang/AST/DynamicRecursiveASTVisitor.h"
#include "clang/AST/ExprObjC.h"
using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

namespace {

// ---------------------------------------------------------------------------
// Levels (PROPOSAL §2.2 item 1): level 1 is what a pointer points to, or what
// a glvalue designates; level k+1 is what the pointer at level k points to.
// ---------------------------------------------------------------------------

/// The most levels told apart.
constexpr unsigned MaxLevel = 62;
using CLevels = uint64_t;
/// Every level.
constexpr CLevels AllLevels = ~CLevels(0) & ~CLevels(1);

CLevels levelBit(unsigned Level) { return CLevels(1) << Level; }

/// What the level type \p T points or refers to, through wrappers and arrays
/// to their element, by the type table (after the fourth audit: an atomic, a
/// typedef, every wrapper); null when it points to nothing.
QualType nextLevel(QualType T, const ASTContext &Context) {
  for (int Depth = 0; !T.isNull() && Depth < 64; ++Depth) {
    switch (castaway::classifyType(T.getTypePtr()).Kind) {
    case castaway::EType::Level:
      return castaway::levelPointee(T);
    case castaway::EType::Wrapper:
      T = castaway::unwrapType(T, Context);
      continue;
    case castaway::EType::Array:
      T = castaway::arrayElement(T);
      continue;
    case castaway::EType::Record:
    case castaway::EType::Function:
    case castaway::EType::Leaf:
    case castaway::EType::Dependent:
    case castaway::EType::NotClassified:
      return {};
    }
    return {};
  }
  return {};
}

/// Whether the walk of \p T through wrappers and arrays meets a type the
/// table doesn't classify.
bool notClassifiedType(QualType T, const ASTContext &Context) {
  for (int Depth = 0; !T.isNull() && Depth < 64; ++Depth) {
    switch (castaway::classifyType(T.getTypePtr()).Kind) {
    case castaway::EType::NotClassified:
      return true;
    case castaway::EType::Wrapper:
      T = castaway::unwrapType(T, Context);
      continue;
    case castaway::EType::Array:
      T = castaway::arrayElement(T);
      continue;
    case castaway::EType::Level:
    case castaway::EType::Record:
    case castaway::EType::Function:
    case castaway::EType::Leaf:
    case castaway::EType::Dependent:
      return false;
    }
    return false;
  }
  return false;
}

/// The type at level \p Level of \p T: with \p Glvalue, level 1 is \p T
/// itself, the object a glvalue designates; else what \p T points to.
QualType levelType(QualType T, unsigned Level, bool Glvalue,
                   const ASTContext &Context) {
  if (T.isNull() || Level == 0)
    return {};
  QualType Current = Glvalue ? T.getNonReferenceType() : nextLevel(T, Context);
  for (unsigned i = 1; i < Level && !Current.isNull(); ++i)
    Current = nextLevel(Current, Context);
  return Current;
}

/// Whether \p T is const, an array by its elements.
bool isConst(QualType T, const ASTContext &Context) {
  return !T.isNull() && Context.getBaseElementType(T).isConstQualified();
}
bool isVolatile(QualType T, const ASTContext &Context) {
  return !T.isNull() && Context.getBaseElementType(T).isVolatileQualified();
}

/// How a conversion from \p Source to \p Target, each read with \p Glvalue,
/// changes the qualifiers level by level, as `-Wcast-qual` compares them:
/// also where the unqualified types differ.
struct CLevelChange {
  /// The levels whose const is taken away.
  CLevels Const = 0;
  /// The levels whose volatile is taken away.
  CLevels Volatile = 0;
  /// Whether const is added below a level that isn't const, which
  /// `-Wcast-qual` warns about (`T **` to `T const **`).
  bool UnsafeAdd = false;
  /// Whether const is added at some level below the first, safely or not
  /// (what C warns about in an implicit conversion).
  bool AddBelow = false;
  /// The levels that aren't const in the target above a level const is
  /// added at (decision 7): through them a pointer to const can be stored
  /// where a pointer to non-const is read back.
  CLevels UnsafeAddLevels = 0;
  /// A type the table doesn't classify at one of the levels: what is taken
  /// away there can't be told (after the fourth audit: reported).
  QualType Unclassified;
};
CLevelChange levelChange(QualType Source, QualType Target, bool Glvalue,
                         const ASTContext &Context) {
  CLevelChange Change;
  bool AllConstAbove = true;
  CLevels NonConstAbove = 0;
  for (unsigned Level = 1; Level <= MaxLevel; ++Level) {
    const QualType From = levelType(Source, Level, Glvalue, Context);
    const QualType To = levelType(Target, Level, Glvalue, Context);
    if (From.isNull() || To.isNull())
      break;
    if (Change.Unclassified.isNull()) {
      if (notClassifiedType(From, Context))
        Change.Unclassified = From;
      else if (notClassifiedType(To, Context))
        Change.Unclassified = To;
    }
    if (isConst(From, Context) && !isConst(To, Context))
      Change.Const |= levelBit(Level);
    if (isVolatile(From, Context) && !isVolatile(To, Context))
      Change.Volatile |= levelBit(Level);
    if (!isConst(From, Context) && isConst(To, Context) && !AllConstAbove &&
        Level > 1)
      Change.UnsafeAdd = true;
    if (!isConst(From, Context) && isConst(To, Context) && Level > 1) {
      Change.AddBelow = true;
      Change.UnsafeAddLevels |= NonConstAbove;
    }
    if (Level >= 1 && !isConst(To, Context)) {
      AllConstAbove = false;
      NonConstAbove |= levelBit(Level);
    }
  }
  return Change;
}

/// The levels of \p T, read with \p Glvalue, that are const.
CLevels constLevels(QualType T, bool Glvalue, const ASTContext &Context) {
  CLevels Levels = 0;
  for (unsigned Level = 1; Level <= MaxLevel; ++Level) {
    const QualType At = levelType(T, Level, Glvalue, Context);
    if (At.isNull())
      break;
    if (isConst(At, Context))
      Levels |= levelBit(Level);
  }
  return Levels;
}

/// The levels of \p T, read with \p Glvalue, that are not const.
CLevels nonConstLevels(QualType T, bool Glvalue, const ASTContext &Context) {
  CLevels Levels = 0;
  for (unsigned Level = 1; Level <= MaxLevel; ++Level) {
    const QualType At = levelType(T, Level, Glvalue, Context);
    if (At.isNull())
      break;
    if (!isConst(At, Context))
      Levels |= levelBit(Level);
  }
  return Levels;
}

/// How many levels a declaration of type \p T has: those of what it points
/// or refers to.
unsigned levelCount(QualType T, const ASTContext &Context) {
  unsigned Count = 0;
  for (QualType Current = nextLevel(T, Context); !Current.isNull();
       Current = nextLevel(Current, Context))
    ++Count;
  return Count;
}

/// \p T's kind by the type table, past its wrappers (\p T becomes what they
/// stand for).
castaway::CTypeNode shapeOf(QualType &T, const ASTContext &Context) {
  T = castaway::unwrapAll(T, Context);
  if (T.isNull())
    return castaway::CTypeNode();
  return castaway::classifyType(T.getTypePtr());
}

/// Whether \p T is a pointer of any kind (a level that isn't a reference),
/// also through wrappers (an atomic pointer, after the fourth audit).
bool isPointerLike(QualType T, const ASTContext &Context) {
  if (T.isNull())
    return false;
  const castaway::CTypeNode Node = shapeOf(T, Context);
  return Node.Kind == castaway::EType::Level &&
         Node.Level != castaway::ELevel::LValueReference &&
         Node.Level != castaway::ELevel::RValueReference;
}

/// Whether \p T holds a pointer to const at some level, also as a member or
/// an element of what it holds by value (sites 6 and 7); or a type the table
/// doesn't classify (what it holds can't be told).
bool holdsPointerToConst(QualType T, const ASTContext &Context,
                         unsigned Depth = 0) {
  if (T.isNull() || Depth > 16)
    return false;
  const castaway::CTypeNode Node = shapeOf(T, Context);
  switch (Node.Kind) {
  case castaway::EType::Level:
    // A reference member refers: what it refers to isn't held by value.
    if (Node.Level == castaway::ELevel::LValueReference ||
        Node.Level == castaway::ELevel::RValueReference)
      return false;
    return constLevels(T, /*Glvalue=*/false, Context) != 0;
  case castaway::EType::Array:
    return holdsPointerToConst(castaway::arrayElement(T), Context, Depth + 1);
  case castaway::EType::Record: {
    const auto *Record = T->getAsRecordDecl();
    if (!Record)
      return false;
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Record);
        Class && Class->hasDefinition())
      for (const CXXBaseSpecifier &Base : Class->bases())
        if (holdsPointerToConst(Base.getType(), Context, Depth + 1))
          return true;
    for (const FieldDecl *Field : Record->fields())
      if (holdsPointerToConst(Field->getType(), Context, Depth + 1))
        return true;
    return false;
  }
  case castaway::EType::NotClassified:
    return true;
  case castaway::EType::Wrapper:
  case castaway::EType::Function:
  case castaway::EType::Leaf:
  case castaway::EType::Dependent:
    return false;
  }
  return false;
}

/// Whether \p T holds a pointer of any kind, also as a member or an element
/// of what it holds by value; or a type the table doesn't classify.
bool holdsPointer(QualType T, const ASTContext &Context, unsigned Depth = 0) {
  if (T.isNull() || Depth > 16)
    return false;
  const castaway::CTypeNode Node = shapeOf(T, Context);
  switch (Node.Kind) {
  case castaway::EType::Level:
    return Node.Level != castaway::ELevel::LValueReference &&
           Node.Level != castaway::ELevel::RValueReference;
  case castaway::EType::Array:
    return holdsPointer(castaway::arrayElement(T), Context, Depth + 1);
  case castaway::EType::Record: {
    const auto *Record = T->getAsRecordDecl();
    if (!Record)
      return false;
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Record);
        Class && Class->hasDefinition())
      for (const CXXBaseSpecifier &Base : Class->bases())
        if (holdsPointer(Base.getType(), Context, Depth + 1))
          return true;
    for (const FieldDecl *Field : Record->fields())
      if (holdsPointer(Field->getType(), Context, Depth + 1))
        return true;
    return false;
  }
  case castaway::EType::NotClassified:
    return true;
  case castaway::EType::Wrapper:
  case castaway::EType::Function:
  case castaway::EType::Leaf:
  case castaway::EType::Dependent:
    return false;
  }
  return false;
}

/// The unqualified type of \p T at every level, past wrappers and arrays, to
/// tell types that differ only by their qualifiers.
QualType stripAllQualifiers(QualType T, const ASTContext &Context) {
  ASTContext &Mutable = const_cast<ASTContext &>(Context); // NOLINT
  for (int Depth = 0; !T.isNull() && Depth < 64; ++Depth) {
    const castaway::CTypeNode Node = castaway::classifyType(T.getTypePtr());
    switch (Node.Kind) {
    case castaway::EType::Wrapper:
      T = castaway::unwrapType(T, Context);
      continue;
    case castaway::EType::Array:
      T = castaway::arrayElement(T);
      continue;
    case castaway::EType::Level: {
      const QualType Pointee =
          stripAllQualifiers(castaway::levelPointee(T), Context);
      switch (Node.Level) {
      case castaway::ELevel::Pointer:
        return Mutable.getPointerType(Pointee);
      case castaway::ELevel::LValueReference:
        return Mutable.getLValueReferenceType(Pointee);
      case castaway::ELevel::RValueReference:
        return Mutable.getRValueReferenceType(Pointee);
      case castaway::ELevel::MemberPointer: {
        const auto *Member = cast<MemberPointerType>(T.getTypePtr());
        return Mutable.getMemberPointerType(
            Pointee, Member->getQualifier(),
            Member->getMostRecentCXXRecordDecl());
      }
      case castaway::ELevel::BlockPointer:
        return Mutable.getBlockPointerType(Pointee);
      case castaway::ELevel::ObjCObjectPointer:
        return Mutable.getObjCObjectPointerType(Pointee);
      case castaway::ELevel::None:
        break;
      }
      return T.getCanonicalType().getUnqualifiedType();
    }
    case castaway::EType::Record:
    case castaway::EType::Function:
    case castaway::EType::Leaf:
    case castaway::EType::Dependent:
    case castaway::EType::NotClassified:
      return T.getCanonicalType().getUnqualifiedType();
    }
  }
  return T;
}

// ---------------------------------------------------------------------------
// The annotation, and its misuses (PROPOSAL §2.1)
// ---------------------------------------------------------------------------

const AnnotateAttr *ownAnnotation(const Decl *D) {
  if (!D)
    return nullptr;
  for (const auto *Attribute : D->specific_attrs<AnnotateAttr>())
    if (Attribute->getAnnotation() == AnnotationCastsAwayConst)
      return Attribute;
  return nullptr;
}

/// Whether \p D is written with the annotation itself, not inherited.
bool writtenAnnotation(const Decl *D) {
  const AnnotateAttr *Attribute = ownAnnotation(D);
  return Attribute && !Attribute->isInherited();
}

/// The function \p Parameter is a parameter of.
const FunctionDecl *functionOf(const ParmVarDecl *Parameter) {
  return dyn_cast_or_null<FunctionDecl>(Parameter->getDeclContext());
}

/// Whether \p Type is an integer that can hold a pointer.
bool isIntegerType(QualType Type) {
  return !Type.isNull() && Type->isIntegerType() && !Type->isBooleanType() &&
         !Type->isEnumeralType();
}

/// Whether \p Type is a reference to an integer that isn't const: declared
/// DMibCastsAwayConst, it has no const to take away, and an integer that
/// holds a pointer is declared so itself (after the second audit).
bool integerReference(QualType Type) {
  if (Type.isNull() || !Type->isReferenceType())
    return false;
  const QualType Referent = Type.getNonReferenceType();
  return isIntegerType(Referent) && !Referent.isConstQualified();
}

/// Whether \p Written, the type of a parameter as written in a template,
/// names (through references and pointers) a type that depends on a template
/// parameter below one of them that isn't const itself: an instantiation can
/// make it const, so another one may have const to take away.
bool writtenCanGainConst(QualType Written) {
  for (int Depth = 0; Depth < 8 && !Written.isNull(); ++Depth) {
    if (!Written->isReferenceType() && !Written->isPointerType())
      return false;
    const QualType Pointee = Written->getPointeeType();
    if (Pointee->isDependentType() && !Pointee.isConstQualified())
      return true;
    Written = Pointee;
  }
  return false;
}

/// The misuse of the annotation on an integer reference (integerReference).
std::string integerReferenceMisuse(const std::string &Is) {
  return Is + "it is a reference to an integer that isn't const, which has "
              "no const to take away, and an integer that holds a pointer is "
              "declared so itself, not a reference to one; declare the "
              "integer itself";
}

/// Whether \p Parameter's function is a lambda's call operator.
bool inLambda(const Decl *D) {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(D))
    return Method->getParent() && Method->getParent()->isLambda();
  return false;
}


/// One position of an object's bytes that holds a scalar: what a bit cast,
/// a typed `memcpy` and a union compare position by position (the one type
/// comparison, after the third audit).
struct CPosition {
  /// From the start of the object, in bytes.
  uint64_t Offset = 0;
  /// The scalar's type (a pointer of any kind, an integer, another scalar).
  QualType Type;
  /// The innermost member it is (a part of), or null.
  const FieldDecl *Field = nullptr;
};
/// The scalar positions of \p T from \p Base: through records (bases and
/// members, all the members of a union at their offset), arrays (each
/// element) and the scalar itself; false when there were more than \p Budget
/// (unknown, so judged as such) or a type whose layout can't be told.
bool positionsOf(QualType T, uint64_t Base, const ASTContext &Context,
                 llvm::SmallVectorImpl<CPosition> &Out, unsigned &Budget,
                 const FieldDecl *Field = nullptr) {
  if (T.isNull() || T->isDependentType() || T->isIncompleteType())
    return false;
  // By the type table: through wrappers (an atomic holds its value at its
  // place), arrays by element, records by member, a level or a leaf as one
  // scalar; what isn't classified can't be told.
  switch (castaway::classifyType(T.getTypePtr()).Kind) {
  case castaway::EType::Wrapper:
    return positionsOf(castaway::unwrapType(T, Context), Base, Context, Out,
                       Budget, Field);
  case castaway::EType::Array: {
    const ConstantArrayType *Array = Context.getAsConstantArrayType(T);
    if (!Array)
      return false;
    const QualType Element = Array->getElementType();
    const uint64_t Size = Context.getTypeSizeInChars(Element).getQuantity();
    const uint64_t Count = Array->getZExtSize();
    for (uint64_t Index = 0; Index < Count; ++Index)
      if (!positionsOf(Element, Base + Index * Size, Context, Out, Budget,
                       Field))
        return false;
    return true;
  }
  case castaway::EType::Function:
  case castaway::EType::Dependent:
  case castaway::EType::NotClassified:
    return false;
  case castaway::EType::Level:
  case castaway::EType::Leaf:
    break;
  case castaway::EType::Record: {
    const auto *Record = T->getAsRecordDecl();
    if (!Record)
      return false;
    const RecordDecl *Definition = Record->getDefinition();
    if (!Definition || Definition->isInvalidDecl())
      return false;
    const ASTRecordLayout &Layout = Context.getASTRecordLayout(Definition);
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Definition)) {
      for (const CXXBaseSpecifier &Specifier : Class->bases()) {
        const CXXRecordDecl *BaseClass =
            Specifier.getType()->getAsCXXRecordDecl();
        // A virtual base's place isn't fixed: unknown.
        if (!BaseClass || Specifier.isVirtual())
          return false;
        if (!positionsOf(Specifier.getType(),
                         Base + Layout.getBaseClassOffset(BaseClass).getQuantity(),
                         Context, Out, Budget))
          return false;
      }
    }
    for (const FieldDecl *Field : Definition->fields()) {
      // A bit-field holds an integer narrower than its unit.
      const uint64_t Offset =
          Base + Context.toCharUnitsFromBits(
                            Layout.getFieldOffset(Field->getFieldIndex()))
                     .getQuantity();
      if (Field->isBitField()) {
        if (Budget == 0)
          return false;
        --Budget;
        Out.push_back({Offset, Context.UnsignedCharTy, Field});
        continue;
      }
      if (!positionsOf(Field->getType(), Offset, Context, Out, Budget, Field))
        return false;
    }
    return true;
  }
  }
  if (Budget == 0)
    return false;
  --Budget;
  Out.push_back({Base, T, Field});
  return true;
}

/// How a scalar position of one type is read back as another: the one type
/// comparison of what a bit cast, a typed copy or a union does.
enum class EPositionChange {
  /// A pointer read back as a pointer: Change tells its levels.
  Pointer,
  /// An integer read back as a pointer (site 3).
  IntegerToPointer,
  /// What isn't a pointer or an integer, or no whole scalar, read back as a
  /// pointer: what it points to can't be told.
  UnknownToPointer,
};
struct CPositionChange {
  EPositionChange Kind = EPositionChange::Pointer;
  uint64_t Offset = 0;
  QualType From;
  QualType To;
  CLevelChange Change;
};
/// Each pointer position of \p To and what \p From holds there; false when
/// either type's positions can't be told. \p Filled gets each member of \p To
/// that a position of \p From that isn't the same member fills.
bool comparePositions(QualType From, QualType To, const ASTContext &Context,
                      llvm::SmallVectorImpl<CPositionChange> &Out,
                      llvm::SmallVectorImpl<const FieldDecl *> *Filled = nullptr) {
  llvm::SmallVector<CPosition, 8> FromPositions;
  llvm::SmallVector<CPosition, 8> ToPositions;
  unsigned FromBudget = 256;
  unsigned ToBudget = 256;
  if (!positionsOf(From, 0, Context, FromPositions, FromBudget) ||
      !positionsOf(To, 0, Context, ToPositions, ToBudget))
    return false;
  for (const CPosition &Target : ToPositions) {
    if (Filled && Target.Field &&
        !llvm::any_of(FromPositions, [&](const CPosition &Source) {
          return Source.Offset == Target.Offset && Source.Field == Target.Field;
        }) &&
        !llvm::is_contained(*Filled, Target.Field))
      Filled->push_back(Target.Field);
    if (!isPointerLike(Target.Type, Context))
      continue;
    CPositionChange Change;
    Change.Offset = Target.Offset;
    Change.To = Target.Type;
    Change.Kind = EPositionChange::UnknownToPointer;
    const uint64_t Size = Context.getTypeSizeInChars(Target.Type).getQuantity();
    for (const CPosition &Source : FromPositions) {
      if (Source.Offset != Target.Offset ||
          static_cast<uint64_t>(Context.getTypeSizeInChars(Source.Type).getQuantity()) != Size)
        continue;
      Change.From = Source.Type;
      if (isPointerLike(Source.Type, Context)) {
        Change.Kind = EPositionChange::Pointer;
        Change.Change =
            levelChange(Source.Type, Target.Type, /*Glvalue=*/false, Context);
      } else if (Source.Type->isIntegerType()) {
        Change.Kind = EPositionChange::IntegerToPointer;
      }
      break;
    }
    Out.push_back(Change);
  }
  return true;
}

} // namespace

/// The analysis of a translation unit: one visitor over every node of it,
/// each classified once by the table (CastAwayConstClassifier), the sites,
/// their roots, their uses and the verdicts.
struct CCallBinding;

class CCastAwayConstAnalysis : public DynamicRecursiveASTVisitor {
public:
  /// Of \p Check, which judges and reports; without one (null) only the
  /// facts of the declarations are asked (castAwayConstTrace and friends).
  CCastAwayConstAnalysis(CastAwayConstCheck *Check, CCastAwayConstFacts &Facts,
                         ASTContext &Context)
      : Check(Check), Facts(Facts), Context(Context),
        SM(Context.getSourceManager()) {
    ShouldVisitTemplateInstantiations = true;
    ShouldVisitImplicitCode = true;
  }

  // ----- the visitor ------------------------------------------------------

  bool TraverseDecl(Decl *D) override;
  bool TraverseStmt(Stmt *S) override;
  /// TraverseStmt of \p S once it is entered.
  bool traverseEntered(Stmt *S);
  bool TraverseTypeLoc(TypeLoc TL, bool TraverseQualifier = true) override;
  bool TraverseType(QualType T, bool TraverseQualifier = true) override;
  bool TraverseTemplateArgumentLoc(const TemplateArgumentLoc &Argument) override;
  bool TraverseConstructorInitializer(CXXCtorInitializer *Init) override;

  /// Whether the translation unit doesn't compile: its casts are only
  /// listed (§5.6).
  bool Uncompilable = false;

  // ----- annotations ------------------------------------------------------

  /// Whether \p D states the annotation where it counts: a function and its
  /// parameters by the one declaration rule (statedAnnotation), a variable on
  /// its first declaration, a member on itself.
  bool stated(const Decl *D) const {
    if (!D)
      return false;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
      if (const FunctionDecl *Function = functionOf(Parameter))
        return statedAnnotation(Function, Parameter->getFunctionScopeIndex(),
                                AnnotationCastsAwayConst) != nullptr;
      return ownAnnotation(Parameter) != nullptr;
    }
    if (const auto *Function = dyn_cast<FunctionDecl>(D))
      return statedAnnotation(Function, std::nullopt,
                              AnnotationCastsAwayConst) != nullptr;
    if (const auto *Variable = dyn_cast<VarDecl>(D))
      return ownAnnotation(Variable->getFirstDecl()) != nullptr;
    return ownAnnotation(D) != nullptr;
  }

  /// The misuse of the annotation on \p D, as the report at the declaration
  /// says it, or empty when it is allowed there (PROPOSAL §2.1).
  std::string misuse(const Decl *D) const;

  /// Whether \p D is declared so and credited: stated, and not a misuse.
  bool credited(const Decl *D) const {
    if (!D)
      return false;
    if (auto Found = Facts.CreditedCache.find(D);
        Found != Facts.CreditedCache.end())
      return Found->second;
    const bool Result = stated(D) && misuse(D).empty() && !overrideMisuse(D);
    Facts.CreditedCache[D] = Result;
    return Result;
  }

  /// Whether \p Function, a declaration of it, what it is instantiated from,
  /// or one of their parameters carries any annotation: without one, nothing
  /// of it is declared so, and nothing is a cast helper.
  bool mayBeAnnotated(const FunctionDecl *Function) const {
    if (!Function)
      return false;
    if (auto Found = Facts.AnnotatedCache.find(Function);
        Found != Facts.AnnotatedCache.end())
      return Found->second;
    bool Result = false;
    llvm::SmallVector<const FunctionDecl *, 4> Work{Function};
    llvm::SmallPtrSet<const FunctionDecl *, 8> Seen;
    while (!Work.empty() && !Result) {
      const FunctionDecl *Current = Work.pop_back_val();
      if (!Current || !Seen.insert(Current).second)
        continue;
      for (const FunctionDecl *Redeclaration : Current->redecls()) {
        if (Redeclaration->hasAttr<AnnotateAttr>())
          Result = true;
        for (const ParmVarDecl *Parameter : Redeclaration->parameters())
          if (Parameter->hasAttr<AnnotateAttr>())
            Result = true;
      }
      Work.push_back(Current->getTemplateInstantiationPattern());
      Work.push_back(Current->getInstantiatedFromMemberFunction());
      if (const FunctionTemplateDecl *Primary = Current->getPrimaryTemplate())
        Work.push_back(Primary->getTemplatedDecl());
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Current))
        for (const CXXMethodDecl *Overridden :
             snapshotOf(Method->overridden_methods()))
          Work.push_back(Overridden);
    }
    Facts.AnnotatedCache[Function] = Result;
    return Result;
  }

  /// Whether \p D, an override or its parameter, is declared so where a
  /// function it overrides isn't: a misuse, credited nowhere (2.1).
  bool overrideMisuse(const Decl *D) const {
    const CXXMethodDecl *Method = dyn_cast<CXXMethodDecl>(D);
    std::optional<unsigned> Index;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
      Method = dyn_cast_or_null<CXXMethodDecl>(functionOf(Parameter));
      Index = Parameter->getFunctionScopeIndex();
    }
    if (!Method)
      return false;
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Method->overridden_methods()))
      if (Index ? (*Index < Overridden->getNumParams() &&
                   !stated(Overridden->getParamDecl(*Index)))
                : !stated(Overridden))
        return true;
    return false;
  }

  /// The levels the parameter \p Parameter of \p Function is a site of at a
  /// call (2.3.1): those its type has const, when it is declared so or the
  /// option CastsAwayConstFunctions lists it; none otherwise.
  bool castsAwayParameter(const FunctionDecl *Function, unsigned Index) const;
  bool castsAwayParameterUncached(const FunctionDecl *Function,
                                  unsigned Index) const;

  /// Whether \p Function is a cast helper (2.2 item 2): the index of its
  /// parameter declared DMibReturnsPart() whose type, without the const of
  /// what it designates, is its result type.
  std::optional<unsigned> castHelperParameter(const FunctionDecl *Function) const;
  std::optional<unsigned>
  castHelperParameterUncached(const FunctionDecl *Function) const;

  // ----- roots (2.2 "Peeling") -------------------------------------------

  enum class ERoot {
    /// A variable, parameter, member or binding, Decl.
    Declaration,
    /// `this` of Function.
    This,
    StringLiteral,
    /// A materialized temporary of const type.
    ConstTemporary,
    /// The result of a call of Function the peeling can't pass.
    Call,
    /// An integer that doesn't peel to a pointer: Decl, or an expression.
    Integer,
    /// A null pointer or integer constant.
    Constant,
    /// An integer narrower than a pointer, which can't carry one (decision
    /// 3c).
    Narrow,
    /// Anything else, E.
    Other,
  };
  struct CRoot {
    ERoot Kind = ERoot::Other;
    const ValueDecl *Decl = nullptr;
    const FunctionDecl *Function = nullptr;
    const Expr *E = nullptr;
    /// The level of the root that the operand's level 1 is: 0 is the root's
    /// own object, 1 what it points or refers to.
    unsigned Level = 0;
    /// The type of the root's object at Level as the root holds it.
    QualType ObjectType;
    /// Whether the root's own object is declared const (Level 0): a `const`
    /// variable or by-value parameter, a `const` member, a part of one.
    bool ConstObject = false;
    /// Of an integer: loaded through a pointer into a non-default address
    /// space (a thread's segment), accepted where what receives it is
    /// declared so.
    bool AddressSpaceLoad = false;
    /// Whether it is a declaration reached across a closure boundary.
    bool Captured = false;
    /// Whether it is a local reference declared DMibCastsAwayConst that the
    /// operand doesn't name itself.
    bool SaysNothing = false;
    /// Of an integer: computed from more than one pointer (decision 3b).
    bool SeveralPointers = false;
    /// Reached through an integer: its levels are those its own type has
    /// const, never those of a pointer expression in between (after the
    /// first audit).
    bool AtRoot = false;
    /// What a depth cut-off stopped at: unknown, so never justified.
    bool CutOff = false;
    /// The by-value pointer member of its object the operand's level 1 is:
    /// what it points to (level 2) is the member's, not the object's (the
    /// report names it).
    const FieldDecl *ViaMember = nullptr;
  };
  using CRoots = llvm::SmallVector<CRoot, 2>;

  /// The roots of the operand \p Operand of a cast that takes const away:
  /// of the object it designates (\p Glvalue), else of what it points to.
  void castOperandRoots(const Expr *Operand, bool Glvalue, CRoots &Roots) {
    const llvm::SaveAndRestore<const VarDecl *> Named(
        SaysItself, flow::localDeclaredUnconst(Operand));
    if (Glvalue)
      objectRoots(Operand, Roots);
    else
      pointerRoots(Operand, Roots);
  }
  /// castAwayConstTrace, of the body Body.
  CCastAwayConstTrace trace(const Expr *Operand);
  /// The roots of the object the glvalue \p E designates.
  void objectRoots(const Expr *E, CRoots &Roots, unsigned Depth = 0);
  /// The roots of what the pointer \p P points to.
  void pointerRoots(const Expr *P, CRoots &Roots, unsigned Depth = 0);
  /// The roots of what the pointer object the glvalue \p X designates, which
  /// is loaded, points to.
  void loadedRoots(const Expr *X, CRoots &Roots, unsigned Depth = 0);
  /// The roots of the integer \p I (site 3): a pointer it is made from
  /// peels on to that pointer's roots (one walk with the pointer peeling,
  /// after the first audit); the roots are judged at their own types
  /// (AtRoot).
  void integerRoots(const Expr *I, CRoots &Roots, unsigned Depth = 0);
  /// One way an integer can be made (decision 3b): the pointers it is made
  /// from, the integers that peel to nothing, and whether an integer
  /// narrower than a pointer was left out (decision 3c).
  struct CIntegerTerms {
    llvm::SmallVector<const Expr *, 2> Pointers;
    /// Integers declared so: each is a pointer operand (STOP 1, decided).
    CRoots Declared;
    CRoots Integers;
    /// The whole integer, through widening conversions alone, is one
    /// expression narrower than a pointer (decision 3c).
    bool Narrow = false;
    /// A tag made from what may hold a pointer was left out (after the
    /// second audit): allowed only beside exactly one whole pointer operand.
    bool PointerTag = false;
    /// An integer narrower than a pointer in a function that makes such an
    /// integer from a pointer: what it holds can't be told (3c, after the
    /// third audit).
    bool Opaque = false;
  };
  using CIntegerAlternatives = llvm::SmallVector<CIntegerTerms, 2>;
  /// The ways the integer \p I can be made: a conditional's arms are
  /// alternatives, integer arithmetic combines its operands' terms. Within
  /// \p Narrowed, an integer narrower than a pointer that the walk can't pass
  /// is accepted only in a function that never makes one from a pointer.
  void integerTerms(const Expr *I, CIntegerAlternatives &Alternatives,
                    unsigned Depth = 0, bool Top = true, bool Narrowed = false);
  /// The terms of \p E, an operand of integer arithmetic: none for a
  /// constant; a tag (maskedTag) holds no pointer, but one made from what
  /// may hold a pointer is marked so (after the second audit); with \p
  /// TagsMove, an operand of a shift or a multiplication, a mask isn't a
  /// tag (its bits are moved into place: after the third audit).
  void operandTerms(const Expr *E, CIntegerAlternatives &Terms, unsigned Depth,
                    bool Narrowed, bool TagsMove = false);
  /// \p Out gets every combination of an alternative of \p Left with one of
  /// \p Right (the terms of an operation of the two).
  static void combineTerms(const CIntegerAlternatives &Left,
                           const CIntegerAlternatives &Right,
                           CIntegerAlternatives &Out) {
    for (const CIntegerTerms &A : Left)
      for (const CIntegerTerms &B : Right) {
        CIntegerTerms Terms = A;
        Terms.Pointers.append(B.Pointers.begin(), B.Pointers.end());
        Terms.Declared.append(B.Declared.begin(), B.Declared.end());
        Terms.Integers.append(B.Integers.begin(), B.Integers.end());
        Terms.Narrow = A.Narrow || B.Narrow;
        Terms.PointerTag = A.PointerTag || B.PointerTag;
        Terms.Opaque = A.Opaque || B.Opaque;
        Out.push_back(std::move(Terms));
      }
  }
  /// Whether the body \p Function itself converts a pointer, or an integer
  /// that may be made from one, to an integer narrower than a pointer
  /// anywhere (decision 3c without store tracking, after the third audit).
  bool narrowsPointers(const Decl *Function);
  /// The roots of the integer made in one of \p Alternatives ways, \p I.
  void alternativeRoots(const Expr *I, CIntegerAlternatives &Alternatives,
                        CRoots &Roots, unsigned Depth);
  /// The levels of \p Root's own type that are const, level 1 its object
  /// at the operand's level 1.
  CLevels rootConstLevels(const CRoot &Root) const {
    CLevels Levels = 0;
    if (Root.Kind == ERoot::StringLiteral || Root.Kind == ERoot::ConstTemporary)
      Levels |= levelBit(1);
    QualType At = Root.ObjectType;
    for (unsigned Level = 1; Level <= MaxLevel && !At.isNull(); ++Level) {
      if (isConst(At, Context))
        Levels |= levelBit(Level);
      At = nextLevel(At, Context);
    }
    return Levels;
  }
  /// Of \p E, an operand of integer arithmetic that is a tag, what it is
  /// masked out of: its outermost operation a mask with an integer constant
  /// below 4096 (STOP 2, decided); null when it isn't a tag.
  const Expr *maskedTag(const Expr *E) const;
  /// Whether \p I is an integer declaration, or an integer result, declared
  /// so.
  bool declaredInteger(const ValueDecl *D) const {
    if (!D)
      return false;
    // (An external function AddressResultFunctions lists: its integer
    // result holds an address, as one declared so.)
    if (const auto *Function = dyn_cast<FunctionDecl>(D);
        Function && isIntegerType(Function->getReturnType()) &&
        listedAddressResult(Function))
      return true;
    if (!credited(D))
      return false;
    if (const auto *Function = dyn_cast<FunctionDecl>(D))
      return isIntegerType(Function->getReturnType());
    return isIntegerType(D->getType());
  }
  /// Whether AddressResultFunctions lists \p Function.
  bool listedAddressResult(const FunctionDecl *Function) const;
  /// Whether \p E is an integer narrower than a pointer (decision 3c).
  bool narrowInteger(const Expr *E) const {
    const QualType Type = E->getType();
    return !Type.isNull() && !Type->isDependentType() &&
           Type->isIntegralOrEnumerationType() &&
           Context.getTypeSize(Type) < Context.getTypeSize(Context.VoidPtrTy);
  }

  // ----- uses (2.2 "Consumption") ---------------------------------------

  enum class EUse {
    Loaded,
    Tested,
    MadeConst,
    Discarded,
    Offset,
    ConvertedToInteger,
    ReadOnlyDeclaration,
    /// Not consumed.
    Kept,
  };
  struct CUse {
    EUse Kind = EUse::Kept;
    /// The function it is returned from, when it is kept by a return.
    const FunctionDecl *ReturnedFrom = nullptr;
    /// When kept: the levels of the site that are kept, those a load or
    /// a conversion to const on the way didn't consume.
    CLevels KeptLevels = 0;
  };
  /// The use of the node being visited (the top of the walk's stack), whose
  /// levels \p Levels are taken away, read with \p Glvalue.
  CUse useOf(CLevels Levels, bool Glvalue);

  // ----- sites -------------------------------------------------------------

  enum class ESite {
    Cast,
    CastHelper,
    IntegerToPointer,
    BitCast,
    MemoryCopy,
    VariableArguments,
    Argument,
    Object,
    Store,
    /// In C, an implicit conversion between pointers that drops const
    /// (decision 6).
    ImplicitConversion,
    /// A view without const of a pointer or integer declared so, formed by
    /// naming it (decision 9).
    DeclaredView,
  };

  /// What a site is about, for the reports at a call.
  struct CSite {
    ESite Kind = ESite::Cast;
    /// The expression of the site, whose use decides consumption.
    const Expr *E = nullptr;
    /// Where it is reported and listed.
    SourceLocation Loc;
    /// The operand, for the listing.
    const Expr *Operand = nullptr;
    /// Of an argument or an object: the parameter and the function.
    const ParmVarDecl *Parameter = nullptr;
    const FunctionDecl *Callee = nullptr;
    /// Of C variable arguments given through a field that holds the
    /// function's pointer: the field (calledField).
    const FieldDecl *CalleeField = nullptr;
    /// Of a store: the declaration stored into.
    const ValueDecl *Stored = nullptr;
    /// Whether a use may consume it.
    bool Consumable = false;
    /// Whether its result is a glvalue (the use's levels).
    bool Glvalue = false;
    /// Of a store or argument: an integer holds the pointer (every level).
    bool IntegerTarget = false;
    /// Of a site written in a macro's body, reported at the expansion: where
    /// it is written, for a note.
    SourceLocation Note;
  };

  /// Judges \p Site, whose operand has \p Roots, at \p Levels.
  void judge(const CSite &Site, const CRoots &Roots, CLevels Levels);

  // ----- what the visitor judges at each node, by its class ---------------

  /// A conversion (EClass::Conversion): a cast of any kind.
  void judgeConversion(const CastExpr *Cast, const castaway::CNode &Node);
  /// A cast or a C implicit conversion \p Site that adds const below the
  /// levels \p Levels that aren't const (decision 7): reported unless
  /// consumed.
  void judgeUnsafeAdd(const CSite &Site, CLevels Levels, StringRef Kind);
  /// In C, an implicit conversion between pointers that changes const
  /// (decision 6).
  void judgeImplicit(const ImplicitCastExpr *Cast);
  /// A call (EClass::Call): its arguments and its object given to their
  /// parameters through the one initialization routine, a cast helper, a
  /// typed copy, a bit cast by a function.
  void judgeCall(const Expr *Call, const castaway::CNode &Node);
  /// An initialization (EClass::Initialization): each entity given its value
  /// here through the one initialization routine.
  void judgeInitialization(const Stmt *S, const castaway::CNode &Node);
  /// A leaf (EClass::Leaf): a name or a member of a pointer or integer
  /// declared so (decision 9), of a function with a parameter or object
  /// declared so (the naming rule), the converted template arguments of a
  /// specialization it names.
  void judgeLeaf(const Expr *E, const castaway::CNode &Node);
  /// What the check doesn't model (EClass::NotClassified).
  void judgeNotClassified(const Stmt *S);
  /// Whether the integer \p I is made from a pointer to const (the integer
  /// walk).
  bool integerOfPointerToConst(const Expr *I);
  /// What a declaration is judged for itself: a misuse of the annotation,
  /// a union, an override, the initializer of a variable or member, the
  /// template arguments it is a specialization with.
  void judgeDeclaration(const Decl *D);
  /// Whether \p Call can be a site at all, told from its declarations alone
  /// (the check's cost: the effects of a call are asked only then).
  bool callMayBeSite(const CallExpr *Call, const CCallBinding &Binding);
  /// Whether the walk's top entry is the value of a template parameter in
  /// an instantiation.
  bool templateParameterUse() const;
  /// Whether the walk's top entry, naming \p Function, only calls it.
  bool namedOnlyForCall(const FunctionDecl *Function);
  /// Where \p Written refers to \p D.
  const Expr *referenceTo(const Expr *Written, const ValueDecl *D) const;

  /// Where an entity is given its value: the one initialization routine's
  /// destinations.
  struct CDestination {
    enum class EKind {
      /// A variable, a member, or the result of a function (its returns).
      Declaration,
      /// A parameter of a callee, also past its last, of C variable
      /// arguments.
      Parameter,
      /// The object a member function is called on.
      Object,
      /// What no declaration names: an element, a base, a temporary, what
      /// `new` makes or `throw` throws, a capture.
      Anonymous,
    };
    EKind Kind = EKind::Anonymous;
    const ValueDecl *Declared = nullptr;
    /// Of a parameter or an object.
    const FunctionDecl *Callee = nullptr;
    unsigned Index = 0;
    /// Of a parameter past the last of the callee's type: C variable
    /// arguments; with the format attribute, which tells what they are.
    bool Variadic = false;
    bool Formatted = false;
    /// The call (for its location and the name of a callee reached through
    /// a pointer).
    const Expr *Call = nullptr;
    /// Of a declaration: an assignment, which stores into what a reference
    /// refers to; one that combines it with what it holds.
    bool Assigned = false;
    bool Compound = false;
    /// Of an object: given by a pointer (`->`).
    bool Arrow = false;
  };
  /// The one initialization routine: \p Value given to \p Into, judged by
  /// what \p Into is (2.3.1, 2.3.4, site 6).
  void initialize(const CDestination &Into, const Expr *Value,
                  const Stmt *Anchor);

  void judgeStore(const ValueDecl *Stored, const Expr *Value, SourceLocation At,
                  const Expr *Anchor, bool Compound = false,
                  bool Assigned = false);
  void judgeArgument(const Expr *Argument, const ParmVarDecl *Parameter,
                     const FunctionDecl *Callee, const Expr *Call);
  /// A bit cast of \p Source to \p Target at \p SiteExpr (site 4, and 3 for
  /// what isn't a pointer), position by position.
  void judgeBitCast(const Expr *SiteExpr, const Expr *Source, QualType Target);
  /// A typed copy of the bytes \p Source points to into what \p Destination
  /// points to (site 5).
  void judgeMemoryCopy(const Expr *Call, const Expr *Destination,
                       const Expr *Source);
  /// Reports each member declared so of \p Filled (a bit cast's or a typed
  /// copy's target member that other bytes fill: a store that isn't judged);
  /// whether there was one.
  bool judgeFilledMembers(const CSite &Site,
                          llvm::ArrayRef<const FieldDecl *> Filled,
                          StringRef Kind);
  /// Whether \p T holds a member declared so (by value, also in a base).
  bool holdsDeclaredMember(QualType T, unsigned Depth = 0) const;
  void judgeUnion(const RecordDecl *Union);
  /// \p Ref names \p Declared: a view without const of a pointer or integer
  /// declared so, formed anywhere but as the destination of a direct store,
  /// is reported unless consumed (decision 9).
  void judgeDeclaredView(const Expr *Ref, const ValueDecl *Declared);
  /// Whether \p D is a pointer or integer declaration (not a reference)
  /// declared so and credited: every store into it is judged (2.3.4), so a
  /// view of it without const may not be formed (decision 9).
  bool declaredSlot(const ValueDecl *D) const {
    if (!D || isa<FunctionDecl>(D) || !credited(D))
      return false;
    const QualType Type = D->getType();
    return !Type->isReferenceType() &&
           (isPointerLike(Type, Context) || isIntegerType(Type));
  }
  /// The report of a view without const of \p D, a declared slot.
  std::string declaredViewText(const ValueDecl *D) const {
    return name(D) +
           " is declared DMibCastsAwayConst, so what is stored in it is "
           "judged where it is stored, but a view of it without const is "
           "made here, through which what is stored in it isn't judged; store "
           "into " +
           name(D) + " directly, or keep the view const";
  }
  void judgeMisuse(const Decl *D);
  /// DMibUncheckedAddress where it isn't for: anything but an integer or
  /// pointer parameter, reported once at the written declaration.
  void judgeUncheckedAddressMisuse(const Decl *D);
  void judgeOverride(const CXXMethodDecl *Override);
  void judgeFunctionReference(const Expr *Ref, const FunctionDecl *Function);
  /// Whether naming \p Function other than as a call is reported: a
  /// parameter of it, or it as a const member function, declared so.
  bool namesAnnotated(const FunctionDecl *Function) const;
  /// Reports the naming of \p Function at \p Loc (judgeFunctionReference).
  void reportNaming(const FunctionDecl *Function, SourceLocation Loc);
  /// The converted template arguments \p Converted of a specialization named
  /// with the written ones \p Written (template arguments from the semantic
  /// result, after the third audit): each that names a function with a
  /// parameter or object declared so, or a pointer or integer declared so,
  /// is a naming or a view, reported where it is written (a default where
  /// the template parameter's default is written), whatever the source
  /// wrote. \p Called is a function the specialization's call runs (an actor
  /// call's binder), which isn't a naming.
  void judgeConvertedArguments(ArrayRef<TemplateArgument> Converted,
                               ArrayRef<TemplateArgumentLoc> Written,
                               const TemplateParameterList *Parameters,
                               SourceLocation Fallback,
                               const FunctionDecl *Called = nullptr);

  /// Lists \p Site with \p Outcome in the debug listing.
  void list(const Expr *E, SourceLocation Loc, const Expr *Operand,
            StringRef Kind, StringRef Outcome, StringRef Detail = "");

private:
  /// An entry of the walk's stack: a statement being visited, or a boundary
  /// (a declaration, a template argument) that uses don't cross.
  enum class EBoundary { None, Declaration, TemplateArgument };
  struct CAncestor {
    const Stmt *S = nullptr;
    EBoundary Boundary = EBoundary::None;
    /// Of a template argument: the expression whose argument it is (a name
    /// or member with explicit template arguments), else null.
    const Stmt *Owner = nullptr;
    /// Of a statement: its classification.
    castaway::CNode Node;
    /// Of a declaration boundary: the declaration.
    const Decl *Declared = nullptr;
  };
  /// The nodes from the outermost statement of the current declaration to
  /// the one being visited.
  std::vector<CAncestor> Ancestors;
  /// The parent of the entry \p Index of the stack, or null at a boundary
  /// or the bottom.
  const Stmt *parentOf(size_t Index) const {
    if (Index == 0 || Ancestors[Index - 1].Boundary != EBoundary::None)
      return nullptr;
    return Ancestors[Index - 1].S;
  }

  /// The declarations being visited, innermost last.
  std::vector<const Decl *> Declarations;
  /// The expressions entered in the code of the innermost declaration
  /// (TraverseStmt); of a default's use, of that use.
  llvm::DenseSet<const Stmt *> Entered;
  /// The parameters traversed in the translation unit (TraverseDecl).
  llvm::DenseSet<const Decl *> EnteredParameters;
  /// The other declarations traversed in the translation unit, by whether in
  /// a default of a non-type template parameter (TraverseDecl).
  llvm::DenseSet<std::pair<const Decl *, unsigned>> EnteredDeclarations;
  /// The types without a location entered there, with the state they are
  /// entered in (TraverseType): a type names others as a DAG.
  llvm::DenseSet<std::pair<const void *, unsigned>> EnteredTypes;
  /// Depth inside unevaluated operands.
  unsigned Unevaluated = 0;
  /// Inside the default argument of a template parameter: judged where
  /// written, also in a template.
  unsigned ParameterDefault = 0;
  /// Of the template arguments being visited: whose they are (a type's are
  /// formed wherever the type is written, also in an unevaluated operand).
  enum class EArguments { None, Type, Expression, Declaration };
  EArguments ArgumentsOwner = EArguments::None;
  const Stmt *ArgumentsExpression = nullptr;

  /// Whether the node being visited is in a template pattern, not an
  /// instantiation, or in an instantiation another file makes with its
  /// explicit instantiation definition (\p Reason tells which).
  bool inPattern(StringRef *Reason = nullptr) const;
  /// The location a report about \p Loc is made at, in user code; invalid in
  /// a system header (§5.7, §5.10).
  SourceLocation reportAt(SourceLocation Loc,
                          SourceLocation *Note = nullptr) const;
  /// Whether \p Loc is code the check doesn't analyse: a system header.
  bool inSystemHeader(SourceLocation Loc) const {
    return Loc.isValid() && SM.isInSystemHeader(SM.getExpansionLoc(Loc)) &&
           SM.isInSystemHeader(SM.getSpellingLoc(Loc));
  }
  /// The name of \p D as reports give it.
  std::string name(const NamedDecl *D) const {
    return D ? diagnosticName(diagnosticDecl(D)) : std::string("''");
  }
  /// The verdict of \p Root at the level \p Level: empty when justified,
  /// with \p Reason; else the report.
  bool justified(const CRoot &Root, unsigned Level, const CSite &Site,
                 const CUse &Use, std::string &Reason) const;
  /// The report of \p Root at \p Site, reported at \p Level.
  std::string reportText(const CRoot &Root, const CSite &Site,
                         unsigned Level) const;
  /// The enclosing function of the body being visited, through lambdas
  /// (for `this`).
  const FunctionDecl *functionOfThis() const;
  /// Whether the walk's entry \p Index, a conversion, is bound to a
  /// parameter or object that takes the const away, or a cast helper's
  /// parameter (not made const again).
  bool boundToCastAway(size_t Index);
  /// Whether the walk's entry \p Index, an argument, is bound to a parameter
  /// that ReadOnlyDeclarations lists.
  bool boundToReadOnly(size_t Index);
  /// The call the walk's entry \p Index is given to, through parentheses and
  /// temporaries, and its parameter's index; or the call whose object it is
  /// (\p Index unset).
  const Expr *boundCall(size_t Index, std::optional<unsigned> &Parameter);
  bool listedReadOnlyParameter(const FunctionDecl *Function,
                               unsigned Index) const;
  bool listedReadOnlyField(const FieldDecl *Field) const;
  /// Whether ReadOnlyDeclarations lists the field \p Field, holding a
  /// function's pointer, by its qualified name, at \p Index or every index.
  bool listedReadOnlyFieldParameter(const FieldDecl *Field,
                                    unsigned Index) const;
  /// Whether the option entry \p Name names \p D: by its qualified name or
  /// its own name, or with a qualifier that names its record through a
  /// typedef or an alias (`z_stream::next_in`).
  bool entryNames(const NamedDecl *D, StringRef Name) const;
  /// The record the qualifier \p Qualifier of an option entry names, looked
  /// up from the translation unit through namespaces, records, typedefs and
  /// aliases; null when it names none.
  const RecordDecl *entryRecord(StringRef Qualifier) const;
  /// The roots of the argument \p Argument given to a parameter of type
  /// \p Type.
  void argumentRoots(const Expr *Argument, QualType Type, CRoots &Roots);
  /// The roots of what a DMibReturnsPart call \p Call gives, or false when it
  /// isn't one that peels.
  bool partRoots(const CallExpr *Call, CRoots &Roots, unsigned Depth);
  /// Whether the pointer local \p Variable is never written after its
  /// initializer in its body (the syntactic scan of 2.2).
  bool writtenOnce(const VarDecl *Variable);
  /// Whether the peeling follows the local \p Variable, named in its own
  /// body, to its initializer: a reference bound once, or a pointer local
  /// declared const or never written after its initializer (2.2); not one
  /// declared so (stated), nor an init capture.
  bool peeledLocal(const VarDecl *Variable);
  /// The declarations a store's destination \p E designates directly:
  /// through wrappers, both arms of a conditional and a comma's right side
  /// (after the first audit; one mechanism with the views of decision 9).
  void destinationDecls(const Expr *E,
                        llvm::SmallVectorImpl<const ValueDecl *> &Decls);
  /// \p E past the conversions that keep a pointer and the wrappers, but not
  /// past an array's decay: an operand of `memcpy` before its conversion to
  /// `void *` (after the third audit).
  const Expr *beforeConversions(const Expr *E) const;

  CastAwayConstCheck *Check;
  CCastAwayConstFacts &Facts;
  ASTContext &Context;
  const SourceManager &SM;
  /// The body being visited: a function, a lambda's call operator, a block,
  /// an Objective-C method; null outside one.
  const Decl *Body = nullptr;
  /// Whether the walk is a trace for the flow engine (castAwayConstTrace):
  /// it stops at the first declaration the object is designated by (a
  /// member, not the object it is a part of), the declaration a view formed
  /// there is of.
  bool Designating = false;
  /// The pointer locals peeled in the current root walk (cycles).
  llvm::SmallPtrSet<const VarDecl *, 8> Peeling;
  /// The local reference declared DMibCastsAwayConst that the operand of the site
  /// whose roots are asked names itself (localDeclaredUnconst), or null.
  const VarDecl *SaysItself = nullptr;
  friend class CastAwayConstCheck;
  friend CCastAwayConstTrace castAwayConstTrace(const Expr *, const Decl *,
                                                CCastAwayConstFacts &,
                                                ASTContext &);
  friend bool castAwayConstPeelsLocal(const VarDecl *, CCastAwayConstFacts &,
                                      ASTContext &);
};

// ===========================================================================
// Option lists
// ===========================================================================

/// The entries of an option list, `Name` or `Name:Index`.
static std::vector<CastAwayConstCheck::CListedEntry>
parseEntries(StringRef List) {
  std::vector<CastAwayConstCheck::CListedEntry> Entries;
  for (StringRef Item : utils::options::parseStringList(List)) {
    Item = Item.trim();
    if (Item.empty())
      continue;
    CastAwayConstCheck::CListedEntry Entry;
    const size_t Colon = Item.rfind(':');
    unsigned Index = 0;
    if (Colon != StringRef::npos && Colon > 0 && Item[Colon - 1] != ':' &&
        !Item.substr(Colon + 1).getAsInteger(10, Index)) {
      Entry.Name = Item.substr(0, Colon).str();
      Entry.Index = static_cast<int>(Index);
    } else
      Entry.Name = Item.str();
    Entries.push_back(std::move(Entry));
  }
  return Entries;
}

/// The library function a builtin \p D stands for (after the fifth audit):
/// clang's spelling `__builtin_<name>` is `<name>`, the name clang calls when
/// it emits the builtin as a library call; its fortified form `__<name>_chk`
/// and its inline form `<name>_inline` are `<name>` too (the same copy, with
/// a size check, or always inlined). Empty for anything else.
static StringRef libraryName(const NamedDecl *D) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(D);
  if (!Function || !Function->getBuiltinID() ||
      !Function->getDeclName().isIdentifier())
    return {};
  StringRef Name = Function->getName();
  if (!Name.consume_front("__builtin_"))
    return {};
  if (Name.starts_with("__") && Name.ends_with("_chk"))
    Name = Name.drop_front(2).drop_back(4);
  Name.consume_back("_inline");
  return Name;
}

/// Whether \p D is named \p Name, by its qualified name or its own name; a
/// builtin also by the library function it stands for (libraryName).
static bool namedAs(const NamedDecl *D, StringRef Name) {
  if (!D || !D->getDeclName().isIdentifier())
    return false;
  if (Name.starts_with("::"))
    Name = Name.drop_front(2);
  if (!Name.contains("::"))
    return D->getName() == Name ||
           (!libraryName(D).empty() && libraryName(D) == Name);
  std::string Qualified = D->getQualifiedNameAsString();
  StringRef Own = Qualified;
  return Own == Name || Own.ends_with(("::" + Name).str());
}

// The built-in lists: the C library's functions that give back a pointer to
// non-const into what they are given as const (PROPOSAL §2.3.8), by the
// parameter they take the const away from.
static constexpr llvm::StringLiteral BuiltInCastsAwayConstFunctions =
    "bsearch:1;strtol:0;strtoul:0;strtoll:0;strtoull:0;strtod:0;strtof:0;"
    "strtold:0;strtoimax:0;strtoumax:0;wcstol:0;wcstoul:0;wcstoll:0;"
    "wcstoull:0;wcstod:0;wcstof:0;wcstold:0;wcstoimax:0;wcstoumax:0;"
    "strchr:0;strrchr:0;strpbrk:0;strstr:0;memchr:0;wcschr:0;wcsrchr:0;"
    "wcspbrk:0;wcsstr:0;wmemchr:0;__builtin_assume_aligned:0";
// The C library's parameters and fields declared without const that only
// read (PROPOSAL §2.3.8, those of the C library; the third-party ones are for
// the options file).
static constexpr llvm::StringLiteral BuiltInReadOnlyDeclarations =
    "execve:1;execve:2;execv:1;iovec::iov_base";
static constexpr llvm::StringLiteral BuiltInMemoryCopyFunctions =
    "memcpy;memmove;mempcpy;memccpy;__builtin_memcpy;__builtin_memmove;"
    "fg_MemCopy;fg_MemMove";
static constexpr llvm::StringLiteral BuiltInBitCastFunctions = "bit_cast";
// The external functions whose integer result holds an address: none built
// in, the platform's belong in the options file (`pthread_self`,
// `_Unwind_GetIP`).
static constexpr llvm::StringLiteral BuiltInAddressResultFunctions = "";

static constexpr llvm::StringLiteral CheckName = "malterlib-cast-away-const";

CCastAwayConstOptions castAwayConstOptions(MalterlibCheck &Check) {
  CCastAwayConstOptions Read;
  // (Enabled: its option set and the check named among this run's checks.)
  Read.bEnabled = Check.boolOptionOf(CheckName, "Enabled", false) &&
                  Check.checkRuns(CheckName);
  Read.CastsAwayConstFunctions = Check.listOptionOf(
      CheckName, "CastsAwayConstFunctions", BuiltInCastsAwayConstFunctions);
  Read.ReadOnlyDeclarations = Check.listOptionOf(
      CheckName, "ReadOnlyDeclarations", BuiltInReadOnlyDeclarations);
  Read.MemoryCopyFunctions = Check.listOptionOf(
      CheckName, "MemoryCopyFunctions", BuiltInMemoryCopyFunctions);
  Read.BitCastFunctions = Check.listOptionOf(CheckName, "BitCastFunctions",
                                             BuiltInBitCastFunctions);
  Read.AddressResultFunctions = Check.listOptionOf(
      CheckName, "AddressResultFunctions", BuiltInAddressResultFunctions);
  return Read;
}

CCastAwayConstFacts::CCastAwayConstFacts(CCastAwayConstOptions Given)
    : Options(std::move(Given)),
      CastsAwayConstFunctions(parseEntries(Options.CastsAwayConstFunctions)),
      ReadOnlyDeclarations(parseEntries(Options.ReadOnlyDeclarations)),
      MemoryCopyFunctions(
          utils::options::parseStringList(Options.MemoryCopyFunctions)),
      BitCastFunctions(
          utils::options::parseStringList(Options.BitCastFunctions)),
      AddressResultFunctions(
          utils::options::parseStringList(Options.AddressResultFunctions)) {}

void CCastAwayConstFacts::clear() {
  CreditedCache.clear();
  ParameterCache.clear();
  HelperCache.clear();
  AnnotatedCache.clear();
  WrittenCache.clear();
  NarrowsCache.clear();
  EntryRecords.clear();
}

CastAwayConstCheck::CastAwayConstCheck(StringRef Name,
                                       ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      Facts(std::make_unique<CCastAwayConstFacts>(castAwayConstOptions(*this))),
      DebugSites(Options.get("DebugSites", "")) {
  Enabled = Facts->Options.bEnabled;
}

void CastAwayConstCheck::storeCheckOptions(ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "Enabled", Enabled);
  Options.store(Opts, "DebugSites", DebugSites);
}

void CastAwayConstCheck::onStartOfTranslationUnit() {
  Facts->clear();
  Reported.clear();
  Listed.clear();
}

bool CastAwayConstCheck::firstReport(SourceLocation Loc,
                                     const std::string &Text) {
  return Reported.insert({Loc.getRawEncoding(), Text}).second;
}

void CastAwayConstCheck::report(SourceLocation Loc, const std::string &Text,
                                const SourceManager &, SourceLocation Note) {
  if (Loc.isInvalid() || UnverifiedBodies || !firstReport(Loc, Text))
    return;
  // Noted with the instantiation the visitor is in.
  if (!ReportScope)
    ClangTidyCheck::diag(Loc, "%0") << Text;
  else {
    const InstantiationScope Scope(*this, ReportScope);
    diag(Loc, "%0") << Text;
  }
  if (Note.isValid())
    diag(Note, "in the body of the macro expanded there, written here",
         DiagnosticIDs::Note);
}

// ===========================================================================
// The visitor: every node of the translation unit, each classified once by
// the table, judged by its class
// ===========================================================================

void CastAwayConstCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  // Off unless enabled: nothing to match, nothing run.
  if (!Enabled)
    return;
  // One visitor over the translation unit, which classifies every node
  // (CastAwayConstClassifier) instead of a matcher for each kind of site.
  Finder->addMatcher(translationUnitDecl().bind("unit"), this);
}

void CastAwayConstCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *Unit = Result.Nodes.getNodeAs<TranslationUnitDecl>("unit");
  if (!Unit)
    return;
  CCastAwayConstAnalysis Analysis(this, *Facts, *Result.Context);
  // Nothing is judged in a translation unit that doesn't compile (§5.6);
  // its casts are listed, so that nothing is left out without a word.
  Analysis.Uncompilable = hasUncompilableErrors(*Result.Context);
  Analysis.TraverseDecl(const_cast<TranslationUnitDecl *>(Unit)); // NOLINT
}

bool CCastAwayConstAnalysis::TraverseDecl(Decl *D) {
  if (!D)
    return true;
  // A parameter, with its default argument, is judged where it is declared,
  // once: the traversal meets a lambda's parameters from its expression and
  // from its type, and with lambdas in default arguments nested in each other
  // a walk of every path is exponential.
  if (isa<ParmVarDecl>(D) && !EnteredParameters.insert(D).second)
    return true;
  // Every other declaration that isn't a local variable's (whose initializer
  // is judged in the body around it) is judged once in the translation unit:
  // its traversal starts from nothing of what is around it (below). One
  // subtree is reachable from several parents (a default argument's
  // expression from every call using it, a default member initializer from
  // every constructor, an opaque value's source), and a lambda in it makes
  // its class a declaration of its own each time: with such defaults
  // calling each other a walk of every path is exponential.
  if (const auto *Local = dyn_cast<VarDecl>(D);
      !isa<ParmVarDecl>(D) && !isa<BindingDecl>(D) &&
      !(Local && Local->isLocalVarDecl()) &&
      !EnteredDeclarations.insert({D, ParameterDefault != 0 ? 1u : 0u}).second)
    return true;
  // Code the check doesn't analyse: a system header's declarations (§5.7).
  if (!isa<TranslationUnitDecl>(D) && D->getLocation().isValid() &&
      SM.isInSystemHeader(SM.getExpansionLoc(D->getLocation())))
    return true;
  const Decl *SavedBody = Body;
  const EArguments SavedOwner = ArgumentsOwner;
  const Stmt *SavedExpression = ArgumentsExpression;
  const unsigned SavedUnevaluated = Unevaluated;
  // Only a local variable's initializer is in the body around it; anything
  // else declared is a body of its own or has none (a member's default
  // initializer, a default argument).
  const auto *Variable = dyn_cast<VarDecl>(D);
  if (!(Variable && Variable->isLocalVarDecl()) && !isa<BindingDecl>(D))
    Body = nullptr;
  // A declaration's own template arguments (an explicit specialization or
  // instantiation) are formed where they are written.
  ArgumentsOwner = EArguments::Declaration;
  ArgumentsExpression = nullptr;
  if (!(Variable && Variable->isLocalVarDecl()))
    Unevaluated = 0;
  const bool Default = isa<NonTypeTemplateParmDecl>(D);
  if (Default)
    ++ParameterDefault;
  Ancestors.push_back({nullptr, EBoundary::Declaration, nullptr, {}, D});
  Declarations.push_back(D);
  // The expressions entered in this declaration's own code (TraverseStmt).
  llvm::DenseSet<const Stmt *> SavedEntered;
  SavedEntered.swap(Entered);
  llvm::DenseSet<std::pair<const void *, unsigned>> SavedTypes;
  SavedTypes.swap(EnteredTypes);
  const Decl *SavedScope = Check->ReportScope;
  if (!isa<TranslationUnitDecl>(D))
    Check->ReportScope = D;
  if (!Uncompilable)
    judgeDeclaration(D);
  bool Result = DynamicRecursiveASTVisitor::TraverseDecl(D);
  // `explicit(expr)` of a constructor, a conversion function or a deduction
  // guide, which the traversal doesn't visit: a constant context like the
  // others (after the fifth audit).
  if (auto *Function = dyn_cast<FunctionDecl>(D); Result && Function)
    if (Expr *Explicit = ExplicitSpecifier::getFromDecl(Function).getExpr())
      Result = TraverseStmt(Explicit);
  Check->ReportScope = SavedScope;
  Entered.swap(SavedEntered);
  EnteredTypes.swap(SavedTypes);
  Declarations.pop_back();
  Ancestors.pop_back();
  if (Default)
    --ParameterDefault;
  Unevaluated = SavedUnevaluated;
  ArgumentsOwner = SavedOwner;
  ArgumentsExpression = SavedExpression;
  Body = SavedBody;
  return Result;
}

bool CCastAwayConstAnalysis::TraverseConstructorInitializer(
    CXXCtorInitializer *Init) {
  // What a constructor's initializers run in is the constructor.
  const Decl *SavedBody = Body;
  if (!Declarations.empty())
    Body = Declarations.back();
  if (!Uncompilable && Init && Init->isMemberInitializer() && Init->getInit())
    if (const FieldDecl *Field = Init->getMember();
        Field && castaway::classify(Init->getInit(), Context).Kind !=
                     castaway::EKind::DefaultInitializer) {
      // A default member initializer is judged where it is written.
      CDestination Into;
      Into.Kind = CDestination::EKind::Declaration;
      Into.Declared = Field;
      initialize(Into, Init->getInit(), Init->getInit());
    }
  const bool Result =
      DynamicRecursiveASTVisitor::TraverseConstructorInitializer(Init);
  Body = SavedBody;
  return Result;
}

bool CCastAwayConstAnalysis::TraverseStmt(Stmt *S) {
  if (!S)
    return true;
  // Each expression is judged once in a declaration's code: an expression can
  // be a child of several (an awaited operand is the `co_await`'s operand and
  // inside its awaiter; a default argument's expression is in each use of it,
  // and a default can use another), and with such nodes nested in each other
  // a walk of every path is exponential.
  if (isa<Expr>(S) && !Entered.insert(S).second)
    return true;
  // The body of a function declared DMibUnverified: its sites aren't
  // reported (its declarations are taken as given; its callers are judged
  // against them).
  if (const auto *Function = Declarations.empty()
                                 ? nullptr
                                 : dyn_cast<FunctionDecl>(Declarations.back());
      Function && Function->getBody() == S && unverifiedFunction(Function)) {
    ++Check->UnverifiedBodies;
    const bool bGoOn = traverseEntered(S);
    --Check->UnverifiedBodies;
    return bGoOn;
  }
  return traverseEntered(S);
}

bool CCastAwayConstAnalysis::traverseEntered(Stmt *S) {
  const castaway::CNode Node = castaway::classify(S, Context);
  const castaway::EClass Class = castaway::classOf(Node.Kind);
  // The syntactic form of what has a semantic one: the semantic one is
  // walked (braces: their semantic form, which has every element converted).
  if (Class == castaway::EClass::SyntacticForm)
    return true;
  // The body of the function being visited starts here.
  const Decl *SavedBody = Body;
  if (!Declarations.empty() && Declarations.back()->getBody() == S)
    Body = Declarations.back();
  // An unevaluated operand of what is around it, by the table (after the
  // fourth audit: also what a selection doesn't select, by the shared
  // helper).
  const unsigned SavedUnevaluated = Unevaluated;
  if (!Ancestors.empty() && Ancestors.back().Boundary == EBoundary::None &&
      Ancestors.back().S &&
      castaway::unevaluatedChild(Ancestors.back().S, Ancestors.back().Node, S))
    ++Unevaluated;
  Ancestors.push_back({S, EBoundary::None, nullptr, Node});
  const EArguments SavedOwner = ArgumentsOwner;
  const Stmt *SavedExpression = ArgumentsExpression;
  if (!Uncompilable || Class == castaway::EClass::Conversion)
    switch (Class) {
    case castaway::EClass::Conversion:
      judgeConversion(cast<CastExpr>(S), Node);
      break;
    case castaway::EClass::Call:
      judgeCall(cast<Expr>(S), Node);
      break;
    case castaway::EClass::Initialization:
      judgeInitialization(S, Node);
      break;
    case castaway::EClass::Leaf:
      judgeLeaf(cast<Expr>(S), Node);
      // The explicit template arguments of what it names are this name's.
      ArgumentsOwner = EArguments::Expression;
      ArgumentsExpression = S;
      break;
    case castaway::EClass::Closure:
      // A lambda declared so is a misuse ([LAMBDA]); its captures are
      // initialized here, its body is its call operator's, visited as a
      // function of its own.
      if (Node.Kind == castaway::EKind::Lambda) {
        const CXXMethodDecl *Operator = cast<LambdaExpr>(S)->getCallOperator();
        bool Annotated = Operator && writtenAnnotation(Operator);
        for (const ParmVarDecl *Parameter :
             Operator ? Operator->parameters() : ArrayRef<ParmVarDecl *>())
          Annotated = Annotated || writtenAnnotation(Parameter);
        if (Annotated)
          Check->report(S->getBeginLoc(),
                       "a lambda or one of its parameters is declared "
                       "DMibCastsAwayConst, which on a lambda is a misuse: its "
                       "body isn't verified as a function's, so nothing is "
                       "credited; declare a named function so instead",
                       SM);
      }
      break;
    case castaway::EClass::NotClassified:
      judgeNotClassified(S);
      break;
    case castaway::EClass::Unevaluated:
      // Its template arguments (a concept-id's) are as unevaluated as it is;
      // a type's formed in it are formed all the same (TraverseTypeLoc).
      ++Unevaluated;
      ArgumentsOwner = EArguments::Expression;
      ArgumentsExpression = nullptr;
      break;
    // Nothing of their own: what they give on, compute or order is judged
    // at their operands.
    case castaway::EClass::Wrapper:
    case castaway::EClass::Operation:
    case castaway::EClass::Statement:
    case castaway::EClass::Dependent:
    case castaway::EClass::SyntacticForm:
      break;
    }
  bool Result = true;
  // The expressions of a statement's attributes (`[[assume(...)]]`) aren't
  // evaluated: walked as unevaluated operands, so what is in them is listed
  // (after the fourth audit).
  for (const Attr *Attribute : Node.Attributes) {
    ++Unevaluated;
    Result = TraverseAttr(const_cast<Attr *>(Attribute)); // NOLINT
    --Unevaluated;
    if (!Result)
      break;
  }
  if (!Result) {
  } else if (Node.Kind == castaway::EKind::InitList) {
    // Braces: only their semantic form (each element converted to what it
    // initializes), which the default traversal visits beside the syntactic
    // one.
    for (Stmt *Child : S->children())
      if (!(Result = TraverseStmt(Child)))
        break;
  } else if (Node.Kind == castaway::EKind::PseudoObject) {
    // What the syntax says is told by what it means: the semantic
    // expressions, an opaque value by its source.
    for (const Expr *Semantic : cast<PseudoObjectExpr>(S)->semantics()) {
      const castaway::CNode Inner = castaway::classify(Semantic, Context);
      const Expr *Walked =
          Inner.Kind == castaway::EKind::OpaqueValue ? Inner.Operand : Semantic;
      if (!(Result = TraverseStmt(const_cast<Expr *>(Walked)))) // NOLINT
        break;
    }
  } else
    Result = DynamicRecursiveASTVisitor::TraverseStmt(S);
  ArgumentsOwner = SavedOwner;
  ArgumentsExpression = SavedExpression;
  Ancestors.pop_back();
  Unevaluated = SavedUnevaluated;
  Body = SavedBody;
  return Result;
}

bool CCastAwayConstAnalysis::TraverseTypeLoc(TypeLoc TL,
                                             bool TraverseQualifier) {
  if (TL.isNull())
    return true;
  const unsigned SavedUnevaluated = Unevaluated;
  const EArguments SavedOwner = ArgumentsOwner;
  switch (castaway::classifyTypeLoc(TL)) {
  case castaway::ETypeLoc::Unevaluated:
    ++Unevaluated;
    break;
  case castaway::ETypeLoc::Specialization: {
    // A specialization named by a type: its converted arguments (formed
    // wherever the type is written, also in an unevaluated operand, which
    // the type leaves).
    const auto Specialization = TL.getAs<TemplateSpecializationTypeLoc>();
    const auto *Type = Specialization
                           ? Specialization.getTypePtr()
                           : nullptr;
    if (!Uncompilable && Type && !Type->isDependentType() &&
        !inSystemHeader(TL.getBeginLoc()) && (!inPattern() || ParameterDefault)) {
      llvm::SmallVector<TemplateArgumentLoc, 4> Written;
      for (unsigned Index = 0; Index < Specialization.getNumArgs(); ++Index)
        Written.push_back(Specialization.getArgLoc(Index));
      const TemplateDecl *Template =
          Type->getTemplateName().getAsTemplateDecl();
      ArrayRef<TemplateArgument> Converted = Type->template_arguments();
      if (const auto *Record = Type->getAsCXXRecordDecl())
        if (const auto *Instance =
                dyn_cast<ClassTemplateSpecializationDecl>(Record))
          Converted = Instance->getTemplateArgs().asArray();
      judgeConvertedArguments(Converted, Written,
                              Template ? Template->getTemplateParameters()
                                       : nullptr,
                              Specialization.getTemplateNameLoc());
    }
    ArgumentsOwner = EArguments::Type;
    break;
  }
  case castaway::ETypeLoc::Plain:
    break;
  }
  const bool Result =
      DynamicRecursiveASTVisitor::TraverseTypeLoc(TL, TraverseQualifier);
  ArgumentsOwner = SavedOwner;
  Unevaluated = SavedUnevaluated;
  return Result;
}

bool CCastAwayConstAnalysis::TraverseType(QualType T, bool TraverseQualifier) {
  // A type without a location (a substituted template argument, a type a
  // declaration has desugared) is traversed once in a declaration's code in
  // each state it can be judged in: a type names others as a DAG (a function
  // type its result and parameters), and a walk of every path is exponential.
  // Judged the same each time it is met, so once is the same.
  if (!EnteredTypes
           .insert({T.getAsOpaquePtr(),
                    (static_cast<unsigned>(ArgumentsOwner) << 1) |
                        (Unevaluated != 0 ? 1u : 0u)})
           .second)
    return true;
  return DynamicRecursiveASTVisitor::TraverseType(T, TraverseQualifier);
}

bool CCastAwayConstAnalysis::TraverseTemplateArgumentLoc(
    const TemplateArgumentLoc &Argument) {
  // A template argument is a boundary for uses: what is written there forms
  // what the specialization is made with. A type's arguments are formed
  // wherever it is written, also in an unevaluated operand.
  const unsigned SavedUnevaluated = Unevaluated;
  if (ArgumentsOwner == EArguments::Type ||
      ArgumentsOwner == EArguments::Declaration)
    Unevaluated = 0;
  Ancestors.push_back(
      {nullptr, EBoundary::TemplateArgument, ArgumentsExpression, {}});
  const bool Result =
      DynamicRecursiveASTVisitor::TraverseTemplateArgumentLoc(Argument);
  Ancestors.pop_back();
  Unevaluated = SavedUnevaluated;
  return Result;
}

bool CCastAwayConstAnalysis::inPattern(StringRef *Reason) const {
  const Decl *Enclosing = Body;
  if (!Enclosing && !Declarations.empty())
    Enclosing = Declarations.back();
  if (!Enclosing)
    return false;
  if (Enclosing->isTemplated() ||
      (Enclosing->getDeclContext() &&
       Enclosing->getDeclContext()->isDependentContext())) {
    if (Reason)
      *Reason = "template-pattern";
    return true;
  }
  if (Body && isExternInstantiation(Body)) {
    if (Reason)
      *Reason = "extern-instantiation";
    return true;
  }
  return false;
}

void CCastAwayConstAnalysis::judgeDeclaration(const Decl *D) {
  // A declaration with the annotation where it isn't for, or misused (2.1).
  if (D->hasAttrs() && D->hasAttr<AnnotateAttr>()) {
    judgeMisuse(D);
    judgeUncheckedAddressMisuse(D);
  }
  if (const auto *Record = dyn_cast<RecordDecl>(D);
      Record && Record->isUnion() && Record->isThisDeclarationADefinition())
    judgeUnion(Record);
  if (const auto *Method = dyn_cast<CXXMethodDecl>(D);
      Method && Method->size_overridden_methods() > 0)
    judgeOverride(Method);
  // The initializer of a variable and the default member initializer of a
  // member: the one initialization routine (2.3.4).
  if (const auto *Variable = dyn_cast<VarDecl>(D);
      Variable && !isa<ParmVarDecl>(Variable) && Variable->getInit()) {
    CDestination Into;
    Into.Kind = CDestination::EKind::Declaration;
    Into.Declared = Variable;
    initialize(Into, Variable->getInit(), Variable->getInit());
  }
  if (const auto *Field = dyn_cast<FieldDecl>(D);
      Field && Field->hasInClassInitializer() &&
      Field->getInClassInitializer()) {
    CDestination Into;
    Into.Kind = CDestination::EKind::Declaration;
    Into.Declared = Field;
    initialize(Into, Field->getInClassInitializer(),
               Field->getInClassInitializer());
  }
  // The template arguments written for a specialization a declaration is
  // (an explicit specialization or instantiation): its converted ones.
  if (const auto *Instance = dyn_cast<ClassTemplateSpecializationDecl>(D);
      Instance && Instance->getTemplateArgsAsWritten() &&
      !inSystemHeader(Instance->getLocation()))
    judgeConvertedArguments(
        Instance->getTemplateArgs().asArray(),
        Instance->getTemplateArgsAsWritten()->arguments(),
        Instance->getSpecializedTemplate()->getTemplateParameters(),
        Instance->getLocation());
  if (const auto *Function = dyn_cast<FunctionDecl>(D);
      Function && Function->getTemplateSpecializationArgsAsWritten() &&
      Function->getTemplateSpecializationArgs() &&
      Function->getPrimaryTemplate() && !inSystemHeader(Function->getLocation()))
    judgeConvertedArguments(
        Function->getTemplateSpecializationArgs()->asArray(),
        Function->getTemplateSpecializationArgsAsWritten()->arguments(),
        Function->getPrimaryTemplate()->getTemplateParameters(),
        Function->getLocation());
}

const FunctionDecl *CCastAwayConstAnalysis::functionOfThis() const {
  const Decl *Current = Body;
  for (int Depth = 0; Current && Depth < 64; ++Depth) {
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Current);
        Method && !Method->getParent()->isLambda())
      return Method;
    const DeclContext *Parent = Current->getDeclContext();
    while (Parent && !isa<FunctionDecl>(Parent) && !isa<BlockDecl>(Parent))
      Parent = Parent->getParent();
    Current = Parent ? Decl::castFromDeclContext(Parent) : nullptr;
  }
  return nullptr;
}


SourceLocation CCastAwayConstAnalysis::reportAt(SourceLocation Loc,
                                                SourceLocation *Note) const {
  if (Loc.isInvalid())
    return Loc;
  // Written in a macro's body: at the expansion, which the rule is broken
  // in, with a note where it is written (after the first audit).
  if (Loc.isMacroID() && !isWrittenWhereExpanded(Loc, SM)) {
    const SourceLocation Expansion = SM.getExpansionLoc(Loc);
    if (Expansion.isValid() && !SM.isInSystemHeader(Expansion) &&
        !SM.isWrittenInScratchSpace(SM.getSpellingLoc(Expansion))) {
      const SourceLocation Spelling = SM.getSpellingLoc(Loc);
      if (Note && !SM.isInSystemHeader(Spelling) &&
          !SM.isWrittenInScratchSpace(Spelling))
        *Note = Spelling;
      return Expansion;
    }
  }
  const SourceLocation At = reportLocation(Loc, SM);
  if (At.isValid())
    return At;
  // Never dropped for lack of a location in user code (§5.10): the macro's
  // expansion point.
  const SourceLocation Expansion = SM.getExpansionLoc(Loc);
  if (Expansion.isValid() && !SM.isInSystemHeader(Expansion))
    return Expansion;
  return {};
}

void CCastAwayConstAnalysis::list(const Expr *E, SourceLocation Loc,
                                  const Expr *Operand, StringRef Kind,
                                  StringRef Outcome, StringRef Detail) {
  if (Check->DebugSites.empty())
    return;
  auto Where = [&](SourceLocation At) {
    if (At.isInvalid())
      return std::string("-");
    const PresumedLoc Presumed = SM.getPresumedLoc(SM.getFileLoc(At));
    if (Presumed.isInvalid())
      return std::string("-");
    return (llvm::Twine(Presumed.getFilename()) + ":" +
            llvm::Twine(Presumed.getLine()) + ":" +
            llvm::Twine(Presumed.getColumn()))
        .str();
  };
  // A site in a macro's body is reported at the expansion; listed where it
  // is written, with the expansion beside it.
  SourceLocation Written = Loc;
  if (E && Loc.isValid()) {
    const SourceLocation Begin = E->getBeginLoc();
    if (Begin.isMacroID() && !isWrittenWhereExpanded(Begin, SM) &&
        SM.getExpansionLoc(Begin) == SM.getExpansionLoc(Loc) &&
        !SM.isWrittenInScratchSpace(SM.getSpellingLoc(Begin)))
      Written = SM.getSpellingLoc(Begin);
  }
  std::string Line;
  llvm::raw_string_ostream Out(Line);
  Out << "cast-away-const-site " << Where(Written) << " operand="
      << Where(Operand ? Operand->getBeginLoc() : SourceLocation())
      << " expansion=" << Where(SM.getExpansionLoc(Loc)) << " " << Kind << " "
      << Outcome;
  if (!Detail.empty())
    Out << " " << Detail;
  if (Check->Listed.insert(Line).second)
    llvm::outs() << Line << "\n";
}

// ===========================================================================
// Misuses (PROPOSAL §2.1)
// ===========================================================================

std::string CCastAwayConstAnalysis::misuse(const Decl *D) const {
  const auto *Named = dyn_cast<NamedDecl>(D);
  const std::string Name = Named ? name(Named) : "''";
  const std::string Is = Name + " is declared DMibCastsAwayConst, but ";
  if (isa<BindingDecl>(D))
    return Name +
           " is a structured binding declared with an annotation "
           "('malterlib-casts-away-const'), which on a binding is a misuse: a "
           "binding names a part of what it decomposes and isn't verified as a "
           "declaration, so it credits nothing; annotate the member it names "
           "instead";
  if (isa<TypedefNameDecl>(D) || isa<EnumDecl>(D) || isa<RecordDecl>(D))
    return Name +
           " is declared with an annotation ('malterlib-casts-away-const') on "
           "a declaration kind it isn't for (a type alias, an enumeration, or "
           "a class where it has no class form): it credits nothing; annotate "
           "the member, parameter, variable or function instead";
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
    const FunctionDecl *Function = functionOf(Parameter);
    // A message to an Objective-C method, or a call of a block, is never
    // judged at its arguments: credited in the body, the annotation would
    // let it change what its callers give as const (after the fourth
    // audit).
    if (isa<ObjCMethodDecl>(Parameter->getDeclContext()))
      return Is + "it is a parameter of an Objective-C method, whose messages "
                  "aren't judged at what they give it, which is a misuse: it "
                  "credits nothing; declare a parameter of a function so "
                  "instead";
    if (isa<BlockDecl>(Parameter->getDeclContext()))
      return Is + "it is a parameter of a block, whose calls aren't judged at "
                  "what they give it, which is a misuse: it credits nothing; "
                  "declare a parameter of a function so instead";
    if (Function && inLambda(Function))
      return "a lambda or one of its parameters is declared "
             "DMibCastsAwayConst, which on a lambda is a misuse: its body "
             "isn't verified as a function's, so nothing is credited; declare "
             "a named function so instead";
    if (Function && bodilessFunction(Function))
      return Name +
             " is declared DMibCastsAwayConst, but has no body of its own to "
             "verify, being defaulted or deleted, which is a misuse: it "
             "credits nothing";
    const QualType Type = Parameter->getType();
    if (Type->isDependentType())
      return "";
    if (Type->isReferenceType() || isPointerLike(Type, Context)) {
      if (constLevels(Type, /*Glvalue=*/false, Context))
        return "";
      // An instantiation whose type has no const has nothing to take away,
      // and is no misuse when the type as WRITTEN can have const at that
      // level in another instantiation (`CUserData *` of a template used
      // with a const and a non-const element type, a forwarding reference
      // `T &&`, also one of a pack, `T &&..._Args`, whose instantiated
      // parameters follow the pattern's by the pack's size). A misuse is
      // only a type that can never have const there.
      if (const ParmVarDecl *Patterned = patternParameterOf(
              Function, Parameter->getFunctionScopeIndex())) {
        QualType WrittenType = Patterned->getType();
        if (const auto *Expansion = WrittenType->getAs<PackExpansionType>())
          WrittenType = Expansion->getPattern();
        if (writtenCanGainConst(WrittenType))
          return "";
      }
      if (integerReference(Type))
        return integerReferenceMisuse(Is);
      return Is + "its type has no const to take away; remove the annotation";
    }
    if (isIntegerType(Type))
      return "";
    return Is + "a parameter by value is a copy of its own, whose const can't "
                "be taken away without undefined behaviour; take it by "
                "pointer or reference";
  }
  if (const auto *Field = dyn_cast<FieldDecl>(D)) {
    const QualType Type = Field->getType();
    if (Type->isDependentType())
      return "";
    if (Field->getParent()->isUnion())
      return Is + "a member of a union shares its bytes with the others, "
                  "through which what is put in it can't be told";
    if (Field->getParent()->isLambda())
      return "a lambda or one of its parameters is declared "
             "DMibCastsAwayConst, which on a lambda is a misuse: its body "
             "isn't verified as a function's, so nothing is credited; declare "
             "a named function so instead";
    if (integerReference(Type))
      return integerReferenceMisuse(Is);
    if (Type->isReferenceType() || isPointerLike(Type, Context) || isIntegerType(Type))
      return "";
    return Is + "it is an object, not a pointer or reference to one; declare "
                "it mutable instead";
  }
  if (const auto *Variable = dyn_cast<VarDecl>(D)) {
    const QualType Type = Variable->getType();
    if (Type->isDependentType())
      return "";
    if (integerReference(Type))
      return integerReferenceMisuse(Is);
    if (Variable->isLocalVarDecl() && !Variable->isStaticLocal()) {
      // Given its value by its declaration only.
      if (Type->isReferenceType() ||
          (isPointerLike(Type, Context) && Type.isConstQualified()) ||
          (isIntegerType(Type) && Type.isConstQualified()))
        return "";
      return Is + "a local is checked only where it is given its value by "
                  "its declaration; declare it a reference or a const pointer";
    }
    if (Type->isReferenceType() || isPointerLike(Type, Context) || isIntegerType(Type))
      return "";
    return Is + "it is an object, not a pointer or reference to one; declare "
                "it without const, or mutable for a member";
  }
  if (const auto *Function = dyn_cast<FunctionDecl>(D)) {
    if (inLambda(Function))
      return "a lambda or one of its parameters is declared "
             "DMibCastsAwayConst, which on a lambda is a misuse: its body "
             "isn't verified as a function's, so nothing is credited; declare "
             "a named function so instead";
    if (bodilessFunction(Function))
      return Name +
             " is declared DMibCastsAwayConst, but has no body of its own to "
             "verify, being defaulted or deleted, which is a misuse: it "
             "credits nothing";
    if (isa<CXXConstructorDecl>(Function) || isa<CXXDestructorDecl>(Function))
      return Name +
             " is declared with an annotation ('malterlib-casts-away-const') "
             "on a declaration kind it isn't for: it credits nothing; see the "
             "annotation's documentation for where it is written";
    const QualType Result = Function->getReturnType();
    if (Result->isDependentType())
      return "";
    // An integer result holds a pointer: each return is judged (Result).
    if (isIntegerType(Result))
      return "";
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    if (Method && Method->isExplicitObjectMemberFunction()) {
      const QualType Object = Method->getParamDecl(0)->getType();
      if ((Object->isReferenceType() || isPointerLike(Object, Context)) &&
          constLevels(Object, false, Context))
        return "";
      return Is + "its explicit object parameter has no const to take away; "
                  "remove the annotation";
    }
    if (Method && Method->isInstance()) {
      if (Method->isConst())
        return "";
      if (isPointerLike(Result, Context) || Result->isReferenceType())
        return Is + "its result isn't an integer that holds a pointer; "
                    "declare the parameter or object whose part it returns "
                    "DMibReturnsPart() instead";
      return Is + "its object isn't const, so there is nothing to take away";
    }
    if (isPointerLike(Result, Context) || Result->isReferenceType())
      return Is + "its result isn't an integer that holds a pointer; declare "
                  "the parameter or object whose part it returns "
                  "DMibReturnsPart() instead";
    return Is + "it is called on no object; declare the parameter instead";
  }
  return "";
}

void CCastAwayConstAnalysis::judgeMisuse(const Decl *D) {
  if (!writtenAnnotation(D))
    return;
  // On a lambda or its parameter: reported at the lambda ([LAMBDA]).
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(D);
      Parameter && inLambda(functionOf(Parameter)))
    return;
  if (inLambda(D))
    return;
  // Once, at the written declaration (§4.2): an instantiation reports at the
  // same location as what it is made from.
  const SourceLocation Loc = reportAt(D->getLocation());
  if (Loc.isInvalid())
    return;
  if (const auto *Function = dyn_cast<FunctionDecl>(D)) {
    // [FIRST] for the function and each of its parameters.
    if (statedOnlyLater(Function, AnnotationCastsAwayConst))
      Check->report(Loc,
                   name(Function) +
                       " is declared DMibCastsAwayConst here, but not where it "
                       "is first declared, so the calls that see only that "
                       "declaration don't know it; declare it so there",
                   SM);
  } else if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
    // [FIRST] for a parameter, then its misuses.
    if (const FunctionDecl *Function = functionOf(Parameter);
        Function && statedOnlyLater(Function, Parameter->getFunctionScopeIndex(),
                                    AnnotationCastsAwayConst))
      Check->report(Loc,
                   name(Parameter) +
                       " is declared DMibCastsAwayConst here, but not where it "
                       "is first declared, so the calls that see only that "
                       "declaration don't know it; declare it so there",
                   SM);
    if (const std::string Text = misuse(Parameter); !Text.empty())
      Check->report(Loc, Text, SM);
    return;
  } else if (const auto *Variable = dyn_cast<VarDecl>(D);
             Variable && !isa<ParmVarDecl>(Variable) &&
             Variable->getFirstDecl() != Variable &&
             !ownAnnotation(Variable->getFirstDecl())) {
    Check->report(Loc,
                 name(Variable) +
                     " is declared DMibCastsAwayConst here, but not where it "
                     "is first declared, so the calls that see only that "
                     "declaration don't know it; declare it so there",
                 SM);
    return;
  }
  if (const std::string Text = misuse(D); !Text.empty())
    Check->report(Loc, Text, SM);
}

void CCastAwayConstAnalysis::judgeUncheckedAddressMisuse(const Decl *D) {
  const bool Written = llvm::any_of(
      D->specific_attrs<AnnotateAttr>(), [](const AnnotateAttr *Attribute) {
        return Attribute->getAnnotation() == AnnotationUncheckedAddress &&
               !Attribute->isInherited();
      });
  if (!Written)
    return;
  const auto *Parameter = dyn_cast<ParmVarDecl>(D);
  if (Parameter) {
    const QualType Type = Parameter->getType();
    // A type that names a template parameter: judged in each instantiation.
    if (Type->isPointerType() || isIntegerType(Type) || Type->isDependentType())
      return;
  }
  // Once, at the written declaration: an instantiation reports at the same
  // location as what it is made from.
  const SourceLocation Loc = reportAt(D->getLocation());
  if (Loc.isInvalid())
    return;
  const auto *Named = dyn_cast<NamedDecl>(D);
  const std::string Name = Named ? name(Named) : "''";
  const StringRef For =
      "the annotation is for an integer or pointer parameter of a conversion "
      "between integers and addresses (fg_UncheckedAddress, "
      "fg_UncheckedInteger), which is a misuse: it credits nothing";
  if (Parameter)
    Check->report(Loc,
                  Name +
                      " is declared DMibUncheckedAddress, but it is "
                      "neither an integer nor a pointer; " +
                      For.str(),
                  SM);
  else
    Check->report(Loc,
                  Name +
                      " is declared DMibUncheckedAddress, but it isn't a "
                      "parameter; " +
                      For.str(),
                  SM);
}

void CCastAwayConstAnalysis::judgeOverride(const CXXMethodDecl *Override) {
  // Nothing to compare unless it or what it overrides carries an annotation.
  if (!mayBeAnnotated(Override))
    return;
  for (const CXXMethodDecl *Overridden :
       snapshotOf(Override->overridden_methods())) {
    if (stated(Override) && !stated(Overridden))
      Check->report(reportAt(Override->getLocation()),
                   name(Override) +
                       " is declared DMibCastsAwayConst, but " +
                       name(Overridden) +
                       ", which it overrides, isn't, so calls through " +
                       name(Overridden) +
                       " give it what they keep const; declare them the same",
                   SM);
    for (unsigned Index = 0; Index < Override->getNumParams() &&
                             Index < Overridden->getNumParams();
         ++Index)
      if (stated(Override->getParamDecl(Index)) &&
          !stated(Overridden->getParamDecl(Index)))
        Check->report(reportAt(Override->getParamDecl(Index)->getLocation()),
                     name(Override->getParamDecl(Index)) + " of " +
                         name(Override) +
                         " is declared DMibCastsAwayConst, but the same "
                         "parameter of " +
                         name(Overridden) +
                         ", which it overrides, isn't, so calls through " +
                         name(Overridden) +
                         " give it what they keep const; declare them the same",
                     SM);
  }
}

bool CCastAwayConstAnalysis::castsAwayParameter(const FunctionDecl *Function,
                                                unsigned Index) const {
  if (!Function || Index >= Function->getNumParams())
    return false;
  // An explicit specialization by its own declaration (namesAnnotated).
  if (Function->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
    Function = Function->getMostRecentDecl();
  const auto Key = std::make_pair(static_cast<const Decl *>(Function), Index);
  if (auto Found = Facts.ParameterCache.find(Key);
      Found != Facts.ParameterCache.end())
    return Found->second;
  const bool Result = castsAwayParameterUncached(Function, Index);
  Facts.ParameterCache[Key] = Result;
  return Result;
}

bool CCastAwayConstAnalysis::castsAwayParameterUncached(
    const FunctionDecl *Function, unsigned Index) const {
  if (mayBeAnnotated(Function)) {
    if (credited(Function->getParamDecl(Index)))
      return true;
    // On a function with an explicit object parameter: as that parameter.
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Index == 0 && Method && Method->isExplicitObjectMemberFunction() &&
        credited(Method))
      return true;
  }
  for (const auto &Entry : Facts.CastsAwayConstFunctions)
    if ((Entry.Index < 0 || static_cast<unsigned>(Entry.Index) == Index) &&
        entryNames(Function, Entry.Name)) {
      // Not an overload that gives back const (libc++'s const strchr).
      const QualType Result = Function->getReturnType();
      if (isPointerLike(Result, Context) &&
          isConst(nextLevel(Result, Context), Context))
        return false;
      return true;
    }
  return false;
}

std::optional<unsigned>
CCastAwayConstAnalysis::castHelperParameter(const FunctionDecl *Function) const {
  if (!Function || !mayBeAnnotated(Function))
    return std::nullopt;
  if (auto Found = Facts.HelperCache.find(Function);
      Found != Facts.HelperCache.end())
    return Found->second < 0 ? std::nullopt
                             : std::optional<unsigned>(Found->second);
  const std::optional<unsigned> Result = castHelperParameterUncached(Function);
  Facts.HelperCache[Function] = Result ? static_cast<int>(*Result) : -1;
  return Result;
}

std::optional<unsigned> CCastAwayConstAnalysis::castHelperParameterUncached(
    const FunctionDecl *Function) const {
  const QualType Result = Function->getReturnType();
  // The object the parameter designates, read without its const, is the
  // object the result designates: a reference to `T const` and a reference
  // of the same kind to `T`, or a pointer to `T const` and a pointer to `T`
  // (the deeper levels and volatile alike). A result that designates another
  // object (`int &f(DMibReturnsPart() CIterator const &)`) or keeps the const
  // makes no helper: the lowering lowers the call of a helper as the step that
  // takes the const away from its argument (CONTRACTS.md §2.12 phase 2).
  auto WithoutConstIs = [&](QualType From, QualType To) {
    From = Context.getCanonicalType(From);
    if (!From.isLocalConstQualified())
      return false;
    From.removeLocalConst();
    return Context.hasSameType(From, To);
  };
  for (unsigned Index = 0; Index < Function->getNumParams(); ++Index) {
    if (!returnsPartOfParameter(Function, Index))
      continue;
    const QualType Parameter = Function->getParamDecl(Index)->getType();
    if (Parameter->isDependentType() || Result->isDependentType())
      continue;
    if ((Parameter->isLValueReferenceType() &&
         Result->isLValueReferenceType()) ||
        (Parameter->isRValueReferenceType() &&
         Result->isRValueReferenceType())) {
      if (WithoutConstIs(Parameter.getNonReferenceType(),
                         Result.getNonReferenceType()))
        return Index;
    } else if (Parameter->isPointerType() && Result->isPointerType()) {
      if (WithoutConstIs(Parameter->getPointeeType(),
                         Result->getPointeeType()))
        return Index;
    }
  }
  return std::nullopt;
}


// ===========================================================================
// Roots (PROPOSAL §2.2 "Peeling"), a closed list, each step by the table
// ===========================================================================

// The kinds of each class, for the walks' switches: a kind added to the table
// is an error in every walk until it is placed (no default).
#define CASES_WRAPPER                                                          \
  case castaway::EKind::Paren:                                                 \
  case castaway::EKind::FullExpression:                                        \
  case castaway::EKind::BindTemporary:                                         \
  case castaway::EKind::OpaqueValue:                                           \
  case castaway::EKind::SubstitutedParameter:                                  \
  case castaway::EKind::DefaultArgument:                                       \
  case castaway::EKind::DefaultInitializer:                                    \
  case castaway::EKind::Selection:                                             \
  case castaway::EKind::PseudoObject:                                          \
  case castaway::EKind::Rewritten:                                             \
  case castaway::EKind::Extension
#define CASES_INITIALIZATION_NO_VALUE                                          \
  case castaway::EKind::DeclarationStatement:                                  \
  case castaway::EKind::InitList:                                              \
  case castaway::EKind::ParenListInit:                                         \
  case castaway::EKind::ArrayInitLoop:                                         \
  case castaway::EKind::Return:                                                \
  case castaway::EKind::Coreturn:                                              \
  case castaway::EKind::Throw:                                                 \
  case castaway::EKind::InitializerList:                                       \
  case castaway::EKind::New:                                                   \
  case castaway::EKind::Assignment:                                            \
  case castaway::EKind::CompoundAssignment:                                    \
  case castaway::EKind::DesignatedUpdate
#define CASES_CALL                                                             \
  case castaway::EKind::FunctionCall:                                          \
  case castaway::EKind::Construction:                                          \
  case castaway::EKind::InheritedConstruction:                                 \
  case castaway::EKind::ObjCMessage:                                           \
  case castaway::EKind::ObjCLiteral
#define CASES_OTHER_LEAF                                                       \
  case castaway::EKind::Literal:                                               \
  case castaway::EKind::VariableArgument:                                      \
  case castaway::EKind::Ivar
#define CASES_ARITHMETIC                                                       \
  case castaway::EKind::Multiplicative:                                        \
  case castaway::EKind::Shift:                                                 \
  case castaway::EKind::Bitwise:                                               \
  case castaway::EKind::Comparison:                                            \
  case castaway::EKind::Logical:                                               \
  case castaway::EKind::LogicalNot:                                            \
  case castaway::EKind::Increment:                                             \
  case castaway::EKind::UnaryArithmetic:                                       \
  case castaway::EKind::RealImaginary:                                         \
  case castaway::EKind::PointerToMember:                                       \
  case castaway::EKind::Vector:                                                \
  case castaway::EKind::Atomic:                                                \
  case castaway::EKind::OffsetOf:                                              \
  case castaway::EKind::Suspension:                                            \
  case castaway::EKind::Destruction:                                           \
  case castaway::EKind::EvaluatedQuery
#define CASES_REST                                                             \
  case castaway::EKind::UnevaluatedOperand:                                    \
  case castaway::EKind::Statement:                                             \
  case castaway::EKind::Lambda:                                                \
  case castaway::EKind::Block:                                                 \
  case castaway::EKind::Dependent:                                             \
  case castaway::EKind::SyntacticForm:                                         \
  case castaway::EKind::NotClassified

/// Whether \p Function is one of \p Names, by its own name, its qualified
/// name, or `std::` and the name.
/// Whether \p Type is a pointer into a non-default address space
/// (`__attribute__((address_space(257)))`, a thread's segment).
static bool nonDefaultAddressSpace(QualType Type) {
  return !Type.isNull() && Type->isPointerType() &&
         Type->getPointeeType().getAddressSpace() != LangAS::Default;
}

static bool listedFunction(const FunctionDecl *Function,
                           llvm::ArrayRef<StringRef> Names) {
  if (!Function || !Function->getDeclName().isIdentifier())
    return false;
  for (StringRef Name : Names)
    if (namedAs(Function, Name))
      return true;
  return false;
}

bool CCastAwayConstAnalysis::listedAddressResult(
    const FunctionDecl *Function) const {
  return listedFunction(Function, Facts.AddressResultFunctions);
}

/// Whether \p Call is `std::as_const`.
static bool isAsConst(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  return Callee && Callee->isInStdNamespace() &&
         Callee->getDeclName().isIdentifier() &&
         Callee->getName() == "as_const" && Call->getNumArgs() == 1;
}
/// Whether \p Call is `std::addressof` or `__builtin_addressof`.
static bool isAddressOf(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee || Call->getNumArgs() != 1)
    return false;
  const unsigned Builtin = Callee->getBuiltinID();
  if (Builtin == Builtin::BI__builtin_addressof ||
      Builtin == Builtin::BIaddressof)
    return true;
  return Callee->isInStdNamespace() && Callee->getDeclName().isIdentifier() &&
         Callee->getName() == "addressof";
}
/// Whether \p Call is `std::launder`.
static bool isLaunder(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee || Call->getNumArgs() != 1)
    return false;
  if (Callee->getBuiltinID() == Builtin::BI__builtin_launder)
    return true;
  return Callee->isInStdNamespace() && Callee->getDeclName().isIdentifier() &&
         Callee->getName() == "launder";
}

static const FunctionProtoType *calleePrototype(const Expr *Callee,
                                                const ASTContext &Context);

/// A call's arguments bound to its callee's parameters, from the call node
/// (the table: its object and how many arguments come before the
/// parameters') and the callee's own type: the one source for which
/// arguments a call has and where each is bound, for every kind of call
/// (after the fourth audit; the coroutine promise's calls are calls like
/// any other).
struct CCallBinding {
  const FunctionDecl *Callee = nullptr;
  const FunctionProtoType *Prototype = nullptr;
  /// The object a member function with an implicit object is called on, and
  /// whether it is given by a pointer; null for none.
  const Expr *Object = nullptr;
  bool Arrow = false;
  /// Each argument, and the index of the parameter it is given (at or past
  /// the prototype's last: C variable arguments).
  llvm::SmallVector<std::pair<const Expr *, unsigned>, 4> Arguments;
  /// The argument the parameter \p Index is given; null for none.
  const Expr *argument(unsigned Index) const {
    for (const auto &[Value, Parameter] : Arguments)
      if (Parameter == Index)
        return Value;
    return nullptr;
  }
  /// The callee has no prototype (C17 and earlier): its arguments are
  /// passed as C variable arguments are, from the first (after the fifth
  /// audit).
  bool NoPrototype = false;
  /// Whether the parameter \p Index is past the prototype's last.
  bool variadic(unsigned Index) const {
    return NoPrototype || (Prototype && Prototype->isVariadic() &&
                           Index >= Prototype->getNumParams());
  }
};
static CCallBinding bindCall(const Expr *E, const ASTContext &Context) {
  CCallBinding Binding;
  const castaway::CNode Node = castaway::classify(E, Context);
  switch (Node.Kind) {
  case castaway::EKind::FunctionCall: {
    const auto *Call = cast<CallExpr>(E);
    Binding.Callee = Call->getDirectCallee();
    Binding.Prototype =
        Binding.Callee ? Binding.Callee->getType()->getAs<FunctionProtoType>()
                       : calleePrototype(Call->getCallee(), Context);
    Binding.NoPrototype =
        Binding.Callee && !Binding.Prototype &&
        Binding.Callee->getType()->getAs<FunctionNoProtoType>() &&
        Binding.Callee->getNumParams() == 0;
    Binding.Object = Node.Operand;
    Binding.Arrow = Node.Arrow;
    for (unsigned Index = Node.ArgumentShift; Index < Call->getNumArgs();
         ++Index)
      Binding.Arguments.push_back(
          {Call->getArg(Index), Index - Node.ArgumentShift});
    return Binding;
  }
  // A constructor's, also one inherited, by the constructor that runs.
  case castaway::EKind::Construction: {
    const auto *Construct = cast<CXXConstructExpr>(E);
    Binding.Callee = functionThatRuns(Construct->getConstructor());
    if (Binding.Callee)
      Binding.Prototype = Binding.Callee->getType()->getAs<FunctionProtoType>();
    for (unsigned Index = 0; Index < Construct->getNumArgs(); ++Index)
      Binding.Arguments.push_back({Construct->getArg(Index), Index});
    return Binding;
  }
  // The placement arguments, given to the allocation function after the
  // size, and the alignment of an over-aligned type.
  case castaway::EKind::New: {
    const auto *New = cast<CXXNewExpr>(E);
    Binding.Callee = New->getOperatorNew();
    if (Binding.Callee)
      Binding.Prototype = Binding.Callee->getType()->getAs<FunctionProtoType>();
    const unsigned Implicit = New->passAlignment() ? 2 : 1;
    for (unsigned Index = 0; Index < New->getNumPlacementArgs(); ++Index)
      Binding.Arguments.push_back({New->getPlacementArg(Index), Index + Implicit});
    return Binding;
  }
  // An Objective-C message's method isn't a function: judgeCall binds its
  // variadic tail; the rest bind nothing a function's parameter is given.
  default:
    return Binding;
  }
}

/// The object \p Call is called on and whether it is given by a pointer
/// (`->`), by its binding; null for none.
static const Expr *objectOfCall(const CallExpr *Call, bool &Arrow,
                                const ASTContext &Context) {
  const CCallBinding Binding = bindCall(Call, Context);
  Arrow = Binding.Arrow;
  return Binding.Object;
}

/// Each element of the aggregate initialization \p Made (braces or
/// parentheses, their semantic form) and the member it initializes: the
/// bases first, then the members but unnamed bit-fields, of a union the one
/// it initializes; none of braces that bind a reference or are transparent.
static void aggregateMembers(
    const Expr *Made, const castaway::CNode &Node, const ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const Expr *, const FieldDecl *>> &Out) {
  llvm::ArrayRef<Expr *> Inits;
  const FieldDecl *UnionField = nullptr;
  switch (Node.Kind) {
  case castaway::EKind::InitList: {
    const auto *List = cast<InitListExpr>(Made);
    if (List->isGLValue() || isTransparentList(List))
      return;
    Inits = List->inits();
    UnionField = List->getInitializedFieldInUnion();
    break;
  }
  case castaway::EKind::ParenListInit: {
    const auto *List = cast<CXXParenListInitExpr>(Made);
    Inits = List->getInitExprs();
    UnionField = List->getInitializedFieldInUnion();
    break;
  }
  default:
    return;
  }
  QualType Type = Made->getType();
  if (shapeOf(Type, Context).Kind != castaway::EType::Record)
    return;
  const RecordDecl *Record = Type->getAsRecordDecl();
  if (!Record)
    return;
  llvm::SmallVector<const FieldDecl *, 8> Targets;
  if (const auto *Class = dyn_cast<CXXRecordDecl>(Record);
      Class && Class->hasDefinition())
    Targets.append(Class->getNumBases(), nullptr);
  if (Record->isUnion())
    Targets.push_back(UnionField);
  else
    for (const FieldDecl *Field : Record->fields())
      if (!Field->isUnnamedBitField())
        Targets.push_back(Field);
  for (unsigned Index = 0; Index < Inits.size() && Index < Targets.size();
       ++Index)
    if (Targets[Index])
      Out.push_back({Inits[Index], Targets[Index]});
}

bool CCastAwayConstAnalysis::partRoots(const CallExpr *Call, CRoots &Roots,
                                       unsigned Depth) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee)
    return false;
  // A cast helper's call is a site of its own: its operand.
  if (const std::optional<unsigned> Helper = castHelperParameter(Callee)) {
    const Expr *Argument = bindCall(Call, Context).argument(*Helper);
    if (!Argument)
      return false;
    if (Callee->getParamDecl(*Helper)->getType()->isReferenceType())
      objectRoots(Argument, Roots, Depth + 1);
    else
      pointerRoots(Argument, Roots, Depth + 1);
    return true;
  }
  // (What can be of another source too is judged as what nothing is declared
  // of.)
  if (returnsPart(Callee) && !everySourceIsPart(Callee))
    return false;
  const bool PartOfObject =
      returnsPartOfObject(Callee) || returnsPartMember(Callee);
  bool Parameters = false;
  for (unsigned Index = 0; !Parameters && Index < Callee->getNumParams();
       ++Index)
    Parameters = returnsPartOfParameter(Callee, Index);
  if (!PartOfObject && !Parameters && !isa<CXXMethodDecl>(Callee))
    return false;
  llvm::SmallVector<std::pair<const Expr *, bool>, 2> Parts;
  bool Arrow = false;
  const Expr *Object = objectOfCall(Call, Arrow, Context);
  if (PartOfObject && Object)
    Parts.push_back({Object, !Arrow});
  for (unsigned Index = 0; Index < Callee->getNumParams(); ++Index) {
    if (!returnsPartOfParameter(Callee, Index))
      continue;
    const QualType Type = Callee->getParamDecl(Index)->getType();
    const Expr *Argument = bindCall(Call, Context).argument(Index);
    // A part of a parameter by value (a view, an iterator) is what the value
    // refers to, which the peeling can't name.
    if (!Argument || !(Type->isReferenceType() || isPointerLike(Type, Context)))
      return false;
    // The value class (a pointer slot's value, round 344): what is loaded
    // from the slot.
    if (returnsLoadedPart(Callee, Index)) {
      if (!Type->isReferenceType())
        return false;
      CRoots Loaded;
      loadedRoots(Argument, Loaded, Depth + 1);
      Roots.append(Loaded.begin(), Loaded.end());
      continue;
    }
    Parts.push_back({Argument, Type->isReferenceType()});
  }
  if (Parts.empty()) {
    // A recognised owner accessor of a declared owner (§3.6): the owner.
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    if (!Method || !Object)
      return false;
    QualType Owner = Object->getType();
    if (!ownerAccessorGivesElement(Call, Method, Owner, nullptr, Context))
      return false;
    Parts.push_back({Object, !Arrow});
  }
  for (const auto &[Part, Glvalue] : Parts)
    if (Glvalue)
      objectRoots(Part, Roots, Depth + 1);
    else
      pointerRoots(Part, Roots, Depth + 1);
  return true;
}

void CCastAwayConstAnalysis::objectRoots(const Expr *E, CRoots &Roots,
                                         unsigned Depth) {
  auto Other = [&](const Expr *At) {
    CRoot Root;
    Root.Kind = ERoot::Other;
    Root.E = At;
    Root.ObjectType = At->getType();
    Roots.push_back(Root);
  };
  if (Depth > 64 || !E) {
    // A cut-off: the root is unknown, so reported (after the first audit).
    CRoot Root;
    Root.E = E;
    Root.CutOff = true;
    Roots.push_back(Root);
    return;
  }
  const castaway::CNode Node = castaway::classify(E, Context);
  switch (Node.Kind) {
  CASES_WRAPPER:
    if (Node.Operand)
      objectRoots(Node.Operand, Roots, Depth + 1);
    else
      Other(E);
    return;
  case castaway::EKind::Cast:
    // A conversion that keeps the object: to a base, to more const, a
    // reinterpretation, a move; one that takes const away is a site itself.
    switch (Node.Conversion) {
    case castaway::EConversion::KeepObject:
      if (E->isGLValue() && Node.Operand->isGLValue()) {
        objectRoots(Node.Operand, Roots, Depth + 1);
        return;
      }
      Other(E);
      return;
    case castaway::EConversion::Load:
    case castaway::EConversion::BitCastLoad:
    case castaway::EConversion::Decay:
    case castaway::EConversion::IntegerToPointer:
    case castaway::EConversion::PointerToInteger:
    case castaway::EConversion::Integral:
    case castaway::EConversion::Null:
    case castaway::EConversion::ToBoolean:
    case castaway::EConversion::ToVoid:
    case castaway::EConversion::UserDefined:
    case castaway::EConversion::ToUnion:
    case castaway::EConversion::Numeric:
    case castaway::EConversion::Dependent:
    case castaway::EConversion::NotClassified:
      Other(E);
      return;
    }
    return;
  case castaway::EKind::Temporary: {
    const castaway::CNode Inner = castaway::classify(Node.Operand, Context);
    const Expr *Temporary = Node.Operand;
    if (castaway::classOf(Inner.Kind) == castaway::EClass::Wrapper &&
        Inner.Operand)
      Temporary = Inner.Operand;
    if (Temporary->isGLValue()) {
      objectRoots(Temporary, Roots, Depth + 1);
      return;
    }
    CRoot Root;
    Root.E = E;
    Root.ObjectType = E->getType();
    Root.Kind = isConst(E->getType(), Context) ? ERoot::ConstTemporary
                                               : ERoot::Other;
    Roots.push_back(Root);
    return;
  }
  case castaway::EKind::String: {
    CRoot Root;
    Root.Kind = ERoot::StringLiteral;
    Root.E = E;
    Root.ObjectType = E->getType();
    Roots.push_back(Root);
    return;
  }
  case castaway::EKind::Name: {
    const ValueDecl *Declared = Node.Declared;
    const auto *Variable = dyn_cast<VarDecl>(Declared);
    const bool Captured = cast<DeclRefExpr>(E)->refersToEnclosingVariableOrCapture() ||
                          (Variable && Variable->isLocalVarDeclOrParm() &&
                           Body && Variable->getParentFunctionOrMethod() &&
                           Variable->getParentFunctionOrMethod() !=
                               dyn_cast<DeclContext>(Body));
    // A reference variable of the same body, bound once: its initializer.
    // (One declared DMibCastsAwayConst says so of itself only: of what is reached
    // through it, or bound to it, the initializer is asked, which nothing has
    // judged. flow::localUnconstReference.)
    const bool bSaysNothing = Variable && Variable != SaysItself &&
                              flow::localUnconstReference(Variable);
    if (Variable && !Captured && Variable->getType()->isReferenceType() &&
        (peeledLocal(Variable) || (bSaysNothing && Variable->getInit())) &&
        Peeling.insert(Variable).second) {
      objectRoots(Variable->getInit(), Roots, Depth + 1);
      Peeling.erase(Variable);
      return;
    }
    CRoot Root;
    Root.Kind = ERoot::Declaration;
    Root.Decl = Declared;
    Root.E = E;
    Root.Captured = Captured;
    Root.Level = Declared->getType()->isReferenceType() ? 1 : 0;
    Root.SaysNothing = bSaysNothing;
    // As the body sees it: a copy captured by a lambda that isn't mutable
    // is const there.
    Root.ObjectType = E->getType();
    Root.ConstObject = Root.Level == 0 && isConst(Declared->getType(), Context);
    if (isa<BindingDecl>(Declared))
      Root.ConstObject = Root.ConstObject || isConst(E->getType(), Context);
    Roots.push_back(Root);
    return;
  }
  case castaway::EKind::Member: {
    const ValueDecl *Declared = Node.Declared;
    const auto *Field = dyn_cast<FieldDecl>(Declared);
    if (!Field) {
      // A static data member named through an object.
      CRoot Root;
      Root.Kind = ERoot::Declaration;
      Root.Decl = Declared;
      Root.E = E;
      Root.Level = Declared->getType()->isReferenceType() ? 1 : 0;
      Root.ObjectType = E->getType();
      Root.ConstObject =
          Root.Level == 0 && isConst(Declared->getType(), Context);
      Roots.push_back(Root);
      return;
    }
    // A member declared so, a reference member, a mutable member or a const
    // member is a root itself; a by-value member is a part of its object.
    // A trace for the flow engine stops at the member: the view is of it.
    if (Designating || stated(Field) || Field->getType()->isReferenceType() ||
        Field->isMutable() || isConst(Field->getType(), Context)) {
      CRoot Root;
      Root.Kind = ERoot::Declaration;
      Root.Decl = Field;
      Root.E = E;
      Root.Level = Field->getType()->isReferenceType() ? 1 : 0;
      Root.ObjectType = E->getType();
      Root.ConstObject =
          Root.Level == 0 && isConst(Field->getType(), Context);
      Roots.push_back(Root);
      return;
    }
    const size_t Before = Roots.size();
    if (Node.Arrow)
      pointerRoots(Node.Operand, Roots, Depth + 1);
    else
      objectRoots(Node.Operand, Roots, Depth + 1);
    // What a by-value pointer member points to isn't a part of its object:
    // the report of level 2 names the member.
    if (isPointerLike(Field->getType(), Context))
      for (size_t Index = Before; Index < Roots.size(); ++Index)
        Roots[Index].ViaMember = Field;
    return;
  }
  case castaway::EKind::Dereference:
    pointerRoots(Node.Operand, Roots, Depth + 1);
    return;
  case castaway::EKind::Subscript:
    if (isPointerLike(Node.Operand->getType(), Context))
      pointerRoots(Node.Operand, Roots, Depth + 1);
    else
      objectRoots(Node.Operand, Roots, Depth + 1);
    return;
  case castaway::EKind::Conditional:
    objectRoots(Node.Operand, Roots, Depth + 1);
    objectRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::Comma:
    objectRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::StatementExpression:
    if (Node.Operand) {
      objectRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Other(E);
    return;
  case castaway::EKind::FunctionCall: {
    const auto *Call = cast<CallExpr>(E);
    if ((isRecognisedMoveOrForward(Call) || isAsConst(Call)) &&
        Call->getNumArgs() >= 1) {
      objectRoots(Call->getArg(0), Roots, Depth + 1);
      return;
    }
    if (partRoots(Call, Roots, Depth))
      return;
    CRoot Root;
    Root.Kind = ERoot::Call;
    Root.Function = Call->getDirectCallee();
    Root.E = E;
    Root.Level = 1;
    Root.ObjectType = E->getType();
    Roots.push_back(Root);
    return;
  }
  case castaway::EKind::CompoundLiteral: {
    CRoot Root;
    Root.Kind = isConst(E->getType(), Context) ? ERoot::ConstTemporary
                                               : ERoot::Other;
    Root.E = E;
    Root.ObjectType = E->getType();
    Roots.push_back(Root);
    return;
  }
  // Anything else: what the object is can't be told beyond its type.
  CASES_INITIALIZATION_NO_VALUE:
  case castaway::EKind::Construction:
  case castaway::EKind::InheritedConstruction:
  case castaway::EKind::ObjCMessage:
  case castaway::EKind::ObjCLiteral:
  case castaway::EKind::This:
  case castaway::EKind::Null:
  CASES_OTHER_LEAF:
  case castaway::EKind::AddressOf:
  case castaway::EKind::Additive:
  CASES_ARITHMETIC:
  CASES_REST:
    Other(E);
    return;
  }
}

void CCastAwayConstAnalysis::pointerRoots(const Expr *P, CRoots &Roots,
                                          unsigned Depth) {
  auto Other = [&](const Expr *At) {
    CRoot Root;
    Root.Kind = ERoot::Other;
    Root.E = At;
    Root.Level = 1;
    Root.ObjectType = nextLevel(At->getType(), Context);
    Roots.push_back(Root);
  };
  auto Unknown = [&](const Expr *At) {
    CRoot Root;
    Root.E = At;
    Root.Level = 1;
    Root.CutOff = true;
    Roots.push_back(Root);
  };
  auto Constant = [&](const Expr *At) {
    CRoot Root;
    Root.Kind = ERoot::Constant;
    Root.E = At;
    Root.Level = 1;
    Roots.push_back(Root);
  };
  if (Depth > 64 || !P) {
    // A cut-off: the root is unknown, so reported (after the first audit).
    Unknown(P);
    return;
  }
  // A bit cast: from an integer as made from it, from a pointer as that
  // pointer; from anything else unknown.
  auto BitCastRoots = [&](const Expr *Source) {
    const QualType From = Source->getType();
    if (isIntegerType(From))
      integerRoots(Source, Roots, Depth + 1);
    else if (isPointerLike(From, Context))
      loadedRoots(Source, Roots, Depth + 1);
    else
      Unknown(P);
  };
  const castaway::CNode Node = castaway::classify(P, Context);
  switch (Node.Kind) {
  CASES_WRAPPER:
    if (Node.Operand)
      pointerRoots(Node.Operand, Roots, Depth + 1);
    else
      Other(P);
    return;
  case castaway::EKind::Cast:
    switch (Node.Conversion) {
    case castaway::EConversion::Load:
      if (!Node.Explicit) {
        loadedRoots(Node.Operand, Roots, Depth + 1);
        return;
      }
      Other(P);
      return;
    case castaway::EConversion::KeepObject:
      // A conversion between pointers keeps what it points to (a site of
      // its own when it takes const away): to a base, to `void const *`, a
      // reinterpretation.
      if (!Node.Explicit || (isPointerLike(Node.Operand->getType(), Context) &&
                             isPointerLike(P->getType(), Context))) {
        pointerRoots(Node.Operand, Roots, Depth + 1);
        return;
      }
      Other(P);
      return;
    case castaway::EConversion::Decay:
      if (!Node.Explicit) {
        objectRoots(Node.Operand, Roots, Depth + 1);
        return;
      }
      Other(P);
      return;
    case castaway::EConversion::Null:
      Constant(P);
      return;
    case castaway::EConversion::IntegerToPointer:
      // A pointer made from an integer: on through the integer to the
      // pointer it was made from (one walk, after the first audit).
      integerRoots(Node.Operand, Roots, Depth + 1);
      return;
    case castaway::EConversion::BitCastLoad:
      BitCastRoots(Node.Operand);
      return;
    case castaway::EConversion::PointerToInteger:
    case castaway::EConversion::Integral:
    case castaway::EConversion::ToBoolean:
    case castaway::EConversion::ToVoid:
    case castaway::EConversion::UserDefined:
    case castaway::EConversion::ToUnion:
    case castaway::EConversion::Numeric:
    case castaway::EConversion::Dependent:
    case castaway::EConversion::NotClassified:
      Other(P);
      return;
    }
    return;
  case castaway::EKind::Null:
    Constant(P);
    return;
  case castaway::EKind::AddressOf:
    objectRoots(Node.Operand, Roots, Depth + 1);
    return;
  case castaway::EKind::Additive:
    // Pointer arithmetic gives a pointer into what the pointer points to.
    if (isPointerLike(Node.Operand->getType(), Context)) {
      pointerRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    if (Node.Binary == BO_Add && isPointerLike(Node.Second->getType(), Context)) {
      pointerRoots(Node.Second, Roots, Depth + 1);
      return;
    }
    Other(P);
    return;
  case castaway::EKind::Comma:
    pointerRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::Conditional:
    pointerRoots(Node.Operand, Roots, Depth + 1);
    pointerRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::StatementExpression:
    if (Node.Operand) {
      pointerRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Other(P);
    return;
  case castaway::EKind::Temporary:
    // A temporary made from a pointer (bound to a forwarding reference of an
    // actor call's binder, the operand of `std::bit_cast`): that pointer.
    if (Node.Operand && !Node.Operand->isGLValue() &&
        isPointerLike(Node.Operand->getType(), Context)) {
      pointerRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Other(P);
    return;
  case castaway::EKind::This: {
    CRoot Root;
    Root.Kind = ERoot::This;
    Root.Function = functionOfThis();
    Root.E = P;
    Root.Level = 1;
    Root.ObjectType = P->getType()->getPointeeType();
    Roots.push_back(Root);
    return;
  }
  case castaway::EKind::FunctionCall: {
    const auto *Call = cast<CallExpr>(P);
    if (isAddressOf(Call)) {
      objectRoots(Call->getArg(0), Roots, Depth + 1);
      return;
    }
    if (isLaunder(Call)) {
      pointerRoots(Call->getArg(0), Roots, Depth + 1);
      return;
    }
    if (Call->getNumArgs() == 1 &&
        listedFunction(Call->getDirectCallee(), Facts.BitCastFunctions)) {
      BitCastRoots(Call->getArg(0));
      return;
    }
    if (partRoots(Call, Roots, Depth))
      return;
    CRoot Root;
    Root.Kind = ERoot::Call;
    Root.Function = Call->getDirectCallee();
    Root.E = P;
    Root.Level = 1;
    Root.ObjectType = nextLevel(P->getType(), Context);
    Roots.push_back(Root);
    return;
  }
  // A null pointer constant written otherwise (an integer literal 0 in C):
  // a constant; anything else can't be told beyond its type.
  CASES_INITIALIZATION_NO_VALUE:
  case castaway::EKind::CompoundLiteral:
  case castaway::EKind::Construction:
  case castaway::EKind::InheritedConstruction:
  case castaway::EKind::ObjCMessage:
  case castaway::EKind::ObjCLiteral:
  case castaway::EKind::Name:
  case castaway::EKind::Member:
  case castaway::EKind::String:
  CASES_OTHER_LEAF:
  case castaway::EKind::Dereference:
  case castaway::EKind::Subscript:
  CASES_ARITHMETIC:
  CASES_REST:
    if (!P->isValueDependent() &&
        P->isNullPointerConstant(Context, Expr::NPC_ValueDependentIsNotNull)) {
      Constant(P);
      return;
    }
    Other(P);
    return;
  }
}

void CCastAwayConstAnalysis::loadedRoots(const Expr *X, CRoots &Roots,
                                         unsigned Depth) {
  if (Depth > 64 || !X) {
    // A cut-off: the root is unknown, so reported (after the first audit).
    CRoot Root;
    Root.E = X;
    Root.Level = 1;
    Root.CutOff = true;
    Roots.push_back(Root);
    return;
  }
  auto Declaration = [&](const ValueDecl *Declared, bool Captured) {
    CRoot Root;
    Root.Kind = ERoot::Declaration;
    Root.Decl = Declared;
    Root.E = X;
    Root.Captured = Captured;
    // What the pointer it holds points to, past a reference to it.
    Root.Level = Declared->getType()->isReferenceType() ? 2 : 1;
    Root.ObjectType = nextLevel(X->getType(), Context);
    Roots.push_back(Root);
  };
  // `*pp`, `p[i]`, a call that gives a pointer object: what it points to is
  // one level below the object.
  auto Below = [&]() {
    CRoots Objects;
    objectRoots(X, Objects, Depth + 1);
    for (CRoot Root : Objects) {
      if (Root.Kind == ERoot::StringLiteral ||
          Root.Kind == ERoot::ConstTemporary)
        Root.Kind = ERoot::Other;
      Root.ConstObject = false;
      Root.ViaMember = nullptr;
      ++Root.Level;
      Root.ObjectType = nextLevel(X->getType(), Context);
      Root.E = X;
      Roots.push_back(Root);
    }
  };
  const castaway::CNode Node = castaway::classify(X, Context);
  switch (Node.Kind) {
  CASES_WRAPPER:
    // Through what keeps designating the same pointer object (the wrappers
    // that don't change what an expression is).
    if (Node.Operand && Node.Kind != castaway::EKind::Selection &&
        Node.Kind != castaway::EKind::PseudoObject &&
        Node.Kind != castaway::EKind::Rewritten &&
        Node.Kind != castaway::EKind::Extension) {
      loadedRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Below();
    return;
  case castaway::EKind::Cast:
    // Through a conversion that keeps designating the same pointer object.
    if (Node.Conversion == castaway::EConversion::KeepObject &&
        X->isGLValue() && Node.Operand->isGLValue() &&
        (!Node.Explicit || isPointerLike(Node.Operand->getType(), Context))) {
      loadedRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Below();
    return;
  case castaway::EKind::FunctionCall:
    if (const auto *Call = cast<CallExpr>(X);
        (isRecognisedMoveOrForward(Call) || isAsConst(Call)) &&
        Call->getNumArgs() >= 1) {
      loadedRoots(Call->getArg(0), Roots, Depth + 1);
      return;
    }
    Below();
    return;
  case castaway::EKind::Conditional:
    loadedRoots(Node.Operand, Roots, Depth + 1);
    loadedRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::Comma:
    loadedRoots(Node.Second, Roots, Depth + 1);
    return;
  case castaway::EKind::Name: {
    const ValueDecl *Declared = Node.Declared;
    const auto *Variable = dyn_cast<VarDecl>(Declared);
    const bool Captured =
        cast<DeclRefExpr>(X)->refersToEnclosingVariableOrCapture() ||
        (Variable && Variable->isLocalVarDeclOrParm() && Body &&
         Variable->getParentFunctionOrMethod() &&
         Variable->getParentFunctionOrMethod() != dyn_cast<DeclContext>(Body));
    if (Variable && !Captured && peeledLocal(Variable) &&
        Peeling.insert(Variable).second) {
      const llvm::scope_exit Done([&] { Peeling.erase(Variable); });
      // A reference to a pointer, bound once: the pointer it is bound to.
      if (Variable->getType()->isReferenceType()) {
        loadedRoots(Variable->getInit(), Roots, Depth + 1);
        return;
      }
      // A pointer local declared const itself, or never written after its
      // initializer: its initializer.
      pointerRoots(Variable->getInit(), Roots, Depth + 1);
      return;
    }
    Declaration(Declared, Captured);
    return;
  }
  case castaway::EKind::Member:
    // A pointer member is a root declaration: what it points to is not a
    // part of the object.
    Declaration(Node.Declared, false);
    return;
  case castaway::EKind::Temporary:
    // A temporary made from a pointer (bound to a reference, the operand of
    // `std::bit_cast`): what is loaded from it is that pointer.
    if (Node.Operand && !Node.Operand->isGLValue() &&
        isPointerLike(Node.Operand->getType(), Context)) {
      pointerRoots(Node.Operand, Roots, Depth + 1);
      return;
    }
    Below();
    return;
  case castaway::EKind::StatementExpression:
  CASES_INITIALIZATION_NO_VALUE:
  case castaway::EKind::CompoundLiteral:
  case castaway::EKind::Construction:
  case castaway::EKind::InheritedConstruction:
  case castaway::EKind::ObjCMessage:
  case castaway::EKind::ObjCLiteral:
  case castaway::EKind::This:
  case castaway::EKind::String:
  case castaway::EKind::Null:
  CASES_OTHER_LEAF:
  case castaway::EKind::Dereference:
  case castaway::EKind::AddressOf:
  case castaway::EKind::Subscript:
  case castaway::EKind::Additive:
  CASES_ARITHMETIC:
  CASES_REST:
    Below();
    return;
  }
}

void CCastAwayConstAnalysis::integerRoots(const Expr *I, CRoots &Roots,
                                          unsigned Depth) {
  CIntegerAlternatives Alternatives;
  integerTerms(I, Alternatives, Depth);
  alternativeRoots(I, Alternatives, Roots, Depth);
}

void CCastAwayConstAnalysis::alternativeRoots(const Expr *I,
                                              CIntegerAlternatives &Alternatives,
                                              CRoots &Roots, unsigned Depth) {
  for (CIntegerTerms &Terms : Alternatives) {
    const size_t Before = Roots.size();
    // Decision 3b: made from exactly one pointer, it is that pointer (a tag,
    // an alignment, an offset), peeled on to that pointer's roots; an
    // integer declared so is such a pointer operand (STOP 1).
    const size_t Count = Terms.Pointers.size() + Terms.Declared.size();
    CRoot Root;
    Root.E = I;
    Root.Level = 1;
    if (Count == 1 && Terms.Pointers.size() == 1) {
      pointerRoots(Terms.Pointers.front(), Roots, Depth + 1);
    } else if (Count == 1) {
      Roots.push_back(Terms.Declared.front());
    } else if (Count > 1) {
      Root.Kind = ERoot::Integer;
      Root.SeveralPointers = true;
      Roots.push_back(Root);
    } else if (Terms.PointerTag || Terms.Opaque) {
      // No whole pointer operand, but a tag made from what may hold a
      // pointer (pieces of a pointer put together again), or an integer
      // narrower than a pointer in a function that makes such integers from
      // pointers: not a constant (after the second and third audits).
      for (const CRoot &Integer : Terms.Integers)
        if (Integer.Kind == ERoot::Integer)
          Roots.push_back(Integer);
      if (Roots.size() == Before) {
        Root.Kind = ERoot::Integer;
        Roots.push_back(Root);
      }
    } else if (Terms.Narrow) {
      // One integer narrower than a pointer in a function that never makes
      // one from a pointer: it can't carry one (decision 3c).
      Root.Kind = ERoot::Narrow;
      Roots.push_back(Root);
    } else if (Terms.Integers.empty()) {
      // Made of constants.
      Root.Kind = ERoot::Constant;
      Roots.push_back(Root);
    } else
      Roots.append(Terms.Integers.begin(), Terms.Integers.end());
    for (size_t Index = Before; Index < Roots.size(); ++Index)
      Roots[Index].AtRoot = true;
  }
}

const Expr *CCastAwayConstAnalysis::maskedTag(const Expr *E) const {
  // Past parentheses and implicit conversions.
  for (int Depth = 0; E && Depth < 64; ++Depth) {
    const castaway::CNode Node = castaway::classify(E, Context);
    if (Node.Kind == castaway::EKind::Paren ||
        (Node.Kind == castaway::EKind::Cast && !Node.Explicit)) {
      E = Node.Operand;
      continue;
    }
    if (Node.Kind != castaway::EKind::Bitwise || Node.Binary != BO_And)
      return nullptr;
    for (const Expr *Side : {Node.Operand, Node.Second}) {
      if (Side->isValueDependent())
        continue;
      if (const std::optional<llvm::APSInt> Value =
              Side->getIntegerConstantExpr(Context);
          Value && !Value->isNegative() && Value->ult(4096))
        return Side == Node.Operand ? Node.Second : Node.Operand;
    }
    return nullptr;
  }
  return nullptr;
}

void CCastAwayConstAnalysis::operandTerms(const Expr *E,
                                          CIntegerAlternatives &Terms,
                                          unsigned Depth, bool Narrowed,
                                          bool TagsMove) {
  // A constant: no pointer.
  if (!E->isValueDependent() && E->isIntegerConstantExpr(Context)) {
    Terms.emplace_back();
    return;
  }
  // A tag masked out of something (STOP 2) holds no pointer operand; made
  // from what may hold a pointer (a pointer, an integer declared so, an
  // integer of a pointer's size whose making isn't seen), it is allowed only
  // beside exactly one whole pointer operand (after the second audit). What
  // it is masked out of is asked as a whole integer: a narrower integer this
  // function didn't make from a pointer holds none. A mask whose bits a
  // shift or a multiplication moves isn't a tag: pieces moved into place
  // can make a whole pointer again (after the third audit).
  if (const Expr *Masked = TagsMove ? nullptr : maskedTag(E)) {
    CIntegerAlternatives Inner;
    integerTerms(Masked, Inner, Depth + 1, /*Top=*/true, Narrowed);
    bool FromPointer = false;
    for (const CIntegerTerms &Alternative : Inner) {
      FromPointer = FromPointer || !Alternative.Pointers.empty() ||
                    !Alternative.Declared.empty() || Alternative.PointerTag ||
                    Alternative.Opaque;
      if (!Alternative.Narrow)
        for (const CRoot &Integer : Alternative.Integers)
          FromPointer = FromPointer || Integer.Kind == ERoot::Integer;
    }
    Terms.emplace_back();
    Terms.back().PointerTag = FromPointer;
    return;
  }
  integerTerms(E, Terms, Depth + 1, /*Top=*/false, Narrowed);
}

void CCastAwayConstAnalysis::integerTerms(const Expr *I,
                                          CIntegerAlternatives &Alternatives,
                                          unsigned Depth, bool Top,
                                          bool Narrowed) {
  // A conditional nested in arithmetic multiplies the alternatives; past
  // this many, the integer is one that peels to nothing.
  static constexpr size_t MaxAlternatives = 16;
  auto Integer = [&](const ValueDecl *Declared) {
    CIntegerTerms Terms;
    CRoot Root;
    Root.Kind = ERoot::Integer;
    Root.Decl = Declared;
    Root.E = I;
    Root.Level = 1;
    // Declared so, it is a pointer operand (STOP 1, decided).
    if (declaredInteger(Declared)) {
      Terms.Declared.push_back(Root);
      Alternatives.push_back(std::move(Terms));
      return;
    }
    Terms.Integers.push_back(Root);
    // Narrower than a pointer, within the whole integer, where the walk
    // can't pass: accepted only in a function that never makes such an
    // integer from a pointer; else an integer whose making isn't seen (3c
    // without store tracking, after the third audit).
    if (Narrowed && narrowInteger(I) && narrowsPointers(Body))
      Terms.Opaque = true;
    Alternatives.push_back(std::move(Terms));
  };
  if (Depth > 64 || !I) {
    Integer(nullptr);
    return;
  }
  // A constant: no pointer, nothing const.
  if (!I->isValueDependent() && I->isIntegerConstantExpr(Context)) {
    CIntegerTerms Terms;
    CRoot Root;
    Root.Kind = ERoot::Constant;
    Root.E = I;
    Root.Level = 1;
    Terms.Integers.push_back(Root);
    Alternatives.push_back(std::move(Terms));
    return;
  }
  // Narrower than a pointer, it can't carry one (decision 3c), when it is
  // the whole integer through widening conversions alone (a narrow part of
  // arithmetic is an integer like any other: `((umint)Hi << 32) | Lo`): the
  // walk goes on through it and its narrowing conversions to its roots
  // (after the second audit), and a pointer it is made from judges it.
  if (Top && !Narrowed && narrowInteger(I)) {
    CIntegerAlternatives Inner;
    integerTerms(I, Inner, Depth + 1, /*Top=*/false, /*Narrowed=*/true);
    for (CIntegerTerms &Terms : Inner) {
      Terms.Narrow = true;
      Alternatives.push_back(std::move(Terms));
    }
    return;
  }
  const castaway::CNode Node = castaway::classify(I, Context);
  switch (Node.Kind) {
  CASES_WRAPPER:
  case castaway::EKind::StatementExpression:
  case castaway::EKind::Temporary:
    // The integer they hold (after the second audit: a materialized
    // temporary, the operand of a bit cast of a prvalue, and a statement
    // expression's value).
    if (Node.Operand) {
      integerTerms(Node.Operand, Alternatives, Depth + 1, Top, Narrowed);
      return;
    }
    Integer(nullptr);
    return;
  // An integer named as an object (the operand of a bit cast).
  case castaway::EKind::Name:
  case castaway::EKind::Member:
    Integer(Node.Declared);
    return;
  case castaway::EKind::Cast:
    switch (Node.Conversion) {
    case castaway::EConversion::PointerToInteger: {
      CIntegerTerms Terms;
      Terms.Pointers.push_back(Node.Operand);
      Alternatives.push_back(std::move(Terms));
      return;
    }
    case castaway::EConversion::Integral:
    case castaway::EConversion::KeepObject: {
      // Through a widening conversion the integer is still the whole one;
      // through a narrowing one the walk goes on to its roots (after the
      // second audit: a pointer truncated and widened back is that pointer).
      const Expr *Inner = Node.Operand;
      const bool Widening =
          !Inner->getType()->isDependentType() &&
          !I->getType()->isDependentType() &&
          Context.getTypeSize(Inner->getType()) <=
              Context.getTypeSize(I->getType());
      integerTerms(Inner, Alternatives, Depth + 1, Top && Widening, Narrowed);
      return;
    }
    case castaway::EConversion::Load: {
      // A load of a name or a member (also through an implicit move's
      // conversion of a returned local).
      const Expr *Loaded = Node.Operand;
      for (int Step = 0; Loaded && Step < 64; ++Step) {
        const castaway::CNode Inner = castaway::classify(Loaded, Context);
        if ((castaway::classOf(Inner.Kind) == castaway::EClass::Wrapper &&
             Inner.Operand) ||
            (Inner.Kind == castaway::EKind::Cast && !Inner.Explicit &&
             Inner.Conversion == castaway::EConversion::KeepObject)) {
          Loaded = Inner.Operand;
          continue;
        }
        if (Inner.Kind == castaway::EKind::Name ||
            Inner.Kind == castaway::EKind::Member) {
          Integer(Inner.Declared);
          return;
        }
        // Loaded through a pointer into a non-default address space.
        if ((Inner.Kind == castaway::EKind::Dereference ||
             Inner.Kind == castaway::EKind::Subscript) &&
            Inner.Operand &&
            nonDefaultAddressSpace(
                Inner.Operand->IgnoreParenImpCasts()->getType())) {
          CIntegerTerms Terms;
          CRoot Root;
          Root.Kind = ERoot::Integer;
          Root.E = I;
          Root.Level = 1;
          Root.AddressSpaceLoad = true;
          Terms.Declared.push_back(Root);
          Alternatives.push_back(std::move(Terms));
          return;
        }
        break;
      }
      Integer(nullptr);
      return;
    }
    case castaway::EConversion::BitCastLoad:
    case castaway::EConversion::Decay:
    case castaway::EConversion::IntegerToPointer:
    case castaway::EConversion::Null:
    case castaway::EConversion::ToBoolean:
    case castaway::EConversion::ToVoid:
    case castaway::EConversion::UserDefined:
    case castaway::EConversion::ToUnion:
    case castaway::EConversion::Numeric:
    case castaway::EConversion::Dependent:
    case castaway::EConversion::NotClassified:
      Integer(nullptr);
      return;
    }
    return;
  case castaway::EKind::Additive:
  case castaway::EKind::Multiplicative:
  case castaway::EKind::Shift:
  case castaway::EKind::Bitwise: {
    // Each operand's terms, a constant none; the operation's terms are
    // every combination of theirs. A mask moved by a shift or a
    // multiplication isn't a tag.
    const bool TagsMove = Node.Kind == castaway::EKind::Shift ||
                          Node.Kind == castaway::EKind::Multiplicative;
    CIntegerAlternatives Left;
    CIntegerAlternatives Right;
    operandTerms(Node.Operand, Left, Depth, Narrowed, TagsMove);
    operandTerms(Node.Second, Right, Depth, Narrowed, TagsMove);
    if (Left.size() * Right.size() + Alternatives.size() > MaxAlternatives) {
      Integer(nullptr);
      return;
    }
    combineTerms(Left, Right, Alternatives);
    return;
  }
  case castaway::EKind::Comma:
    integerTerms(Node.Second, Alternatives, Depth + 1, Top, Narrowed);
    return;
  case castaway::EKind::UnaryArithmetic:
    integerTerms(Node.Operand, Alternatives, Depth + 1, /*Top=*/false,
                 Narrowed);
    return;
  case castaway::EKind::Conditional:
    integerTerms(Node.Operand, Alternatives, Depth + 1, Top, Narrowed);
    integerTerms(Node.Second, Alternatives, Depth + 1, Top, Narrowed);
    if (Alternatives.size() > MaxAlternatives) {
      Alternatives.clear();
      Integer(nullptr);
    }
    return;
  case castaway::EKind::FunctionCall: {
    // A function whose result is declared to be what exactly one of its
    // parameters is (DMibReturnsPart, DMibForwardsArgument: an alignment
    // helper on an integer made from a pointer): that argument, as the
    // arithmetic written out would be.
    const auto *Call = cast<CallExpr>(I);
    if (const FunctionDecl *Callee = Call->getDirectCallee();
        Callee && !declaredInteger(Callee) && I->getType()->isIntegralType(Context)) {
      const Expr *Source = nullptr;
      unsigned nSources = 0;
      for (unsigned k = 0; k < Callee->getNumParams() && k < Call->getNumArgs();
           ++k)
        if (resultRefersToParameter(Callee, k)) {
          Source = Call->getArg(k);
          ++nSources;
        }
      if (nSources == 1) {
        integerTerms(Source, Alternatives, Depth + 1, Top, Narrowed);
        return;
      }
    }
    // A function result declared so (Result).
    Integer(Call->getDirectCallee());
    return;
  }
  CASES_INITIALIZATION_NO_VALUE:
  case castaway::EKind::CompoundLiteral:
  case castaway::EKind::Construction:
  case castaway::EKind::InheritedConstruction:
  case castaway::EKind::ObjCMessage:
  case castaway::EKind::ObjCLiteral:
  case castaway::EKind::This:
  case castaway::EKind::String:
  case castaway::EKind::Null:
  CASES_OTHER_LEAF:
  case castaway::EKind::Dereference:
  case castaway::EKind::AddressOf:
  case castaway::EKind::Subscript:
  case castaway::EKind::Comparison:
  case castaway::EKind::Logical:
  case castaway::EKind::LogicalNot:
  case castaway::EKind::Increment:
  case castaway::EKind::RealImaginary:
  case castaway::EKind::PointerToMember:
  case castaway::EKind::Vector:
  case castaway::EKind::Atomic:
  case castaway::EKind::OffsetOf:
  case castaway::EKind::Suspension:
  case castaway::EKind::Destruction:
  case castaway::EKind::EvaluatedQuery:
  CASES_REST:
    Integer(nullptr);
    return;
  }
}

bool CCastAwayConstAnalysis::narrowsPointers(const Decl *Function) {
  if (!Function || !Function->getBody())
    return false;
  if (auto Found = Facts.NarrowsCache.find(Function);
      Found != Facts.NarrowsCache.end())
    return Found->second;
  Facts.NarrowsCache[Function] = false;
  // Every conversion of the body (not of a closure's body, another
  // function) to an integer narrower than a pointer: from a pointer, from an
  // integer the walk makes from a pointer (or a tag of one, or an integer
  // declared so), or from an integer of a pointer's size whose making isn't
  // seen when the function makes an integer from a pointer anywhere (which
  // may be what is narrowed: no store is tracked).
  bool Narrows = false;
  bool Unknown = false;
  bool FromPointer = false;
  llvm::SmallVector<const Stmt *, 64> Work{Function->getBody()};
  // Each node once (a node can be a child of several: an awaited operand).
  llvm::DenseSet<const Stmt *> Seen;
  const Decl *SavedBody = Body;
  Body = Function;
  while (!Work.empty() && !Narrows) {
    const Stmt *S = Work.pop_back_val();
    if (!S || !Seen.insert(S).second)
      continue;
    const castaway::CNode Node = castaway::classify(S, Context);
    if (castaway::classOf(Node.Kind) == castaway::EClass::Closure)
      continue;
    for (const Stmt *Child : S->children())
      Work.push_back(Child);
    if (Node.Kind != castaway::EKind::Cast)
      continue;
    if (Node.Conversion == castaway::EConversion::PointerToInteger) {
      FromPointer = true;
      if (narrowInteger(cast<Expr>(S)))
        Narrows = true;
      continue;
    }
    if (Node.Conversion != castaway::EConversion::Integral ||
        !narrowInteger(cast<Expr>(S)) || narrowInteger(Node.Operand))
      continue;
    CIntegerAlternatives Alternatives;
    integerTerms(Node.Operand, Alternatives, 0, /*Top=*/false,
                 /*Narrowed=*/false);
    for (const CIntegerTerms &Terms : Alternatives) {
      Narrows = Narrows || !Terms.Pointers.empty() || !Terms.Declared.empty() ||
                Terms.PointerTag || Terms.Opaque;
      for (const CRoot &Integer : Terms.Integers)
        Unknown = Unknown || Integer.Kind == ERoot::Integer;
    }
  }
  Body = SavedBody;
  Narrows = Narrows || (Unknown && FromPointer);
  Facts.NarrowsCache[Function] = Narrows;
  return Narrows;
}

// ===========================================================================
// Pointer locals written only by their initializer (2.2: the syntactic scan)
// ===========================================================================

bool CCastAwayConstAnalysis::peeledLocal(const VarDecl *Variable) {
  if (!Variable || stated(Variable) || !Variable->isLocalVarDecl() ||
      Variable->isInitCapture() || !Variable->getInit())
    return false;
  if (Variable->getType()->isReferenceType())
    return true;
  return Variable->hasLocalStorage() &&
         isPointerLike(Variable->getType(), Context) &&
         (Variable->getType().isConstQualified() || writtenOnce(Variable));
}

bool CCastAwayConstAnalysis::writtenOnce(const VarDecl *Variable) {
  const DeclContext *Owner = Variable->getParentFunctionOrMethod();
  const Decl *Function = Owner ? Decl::castFromDeclContext(Owner) : nullptr;
  if (!Function)
    return false;
  auto &Cache = Facts.WrittenCache;
  auto Found = Cache.find(Function);
  if (Found == Cache.end()) {
    llvm::DenseSet<const VarDecl *> Written;
    const Stmt *Code = Function->getBody();
    // Every use of a local that isn't a read: an assignment, a step, its
    // address, a non-const reference bound to it, a by-reference capture,
    // and anything else that isn't only reading its value. Only a load
    // reads: any reference bound to it, to const too, can be cast back and
    // written through (after the first audit).
    // Each node once with each parent it is met under (an awaited operand is
    // the `co_await`'s operand and inside its awaiter: a walk of every path
    // through such nested nodes is exponential); what it is depends on the
    // parent only.
    llvm::SmallVector<std::tuple<const Stmt *, castaway::CNode, const Stmt *>,
                      64>
        Work;
    llvm::DenseSet<std::pair<const Stmt *, const Stmt *>> Seen;
    if (Code)
      Work.push_back({Code, castaway::CNode(), nullptr});
    while (!Work.empty()) {
      auto [S, Parent, ParentStmt] = Work.pop_back_val();
      if (!S || !Seen.insert({S, ParentStmt}).second)
        continue;
      const castaway::CNode Node = castaway::classify(S, Context);
      switch (Node.Kind) {
      case castaway::EKind::Lambda: {
        const auto *Lambda = cast<LambdaExpr>(S);
        for (const LambdaCapture &Capture : Lambda->captures())
          if (Capture.capturesVariable() &&
              Capture.getCaptureKind() == LCK_ByRef)
            if (const auto *Captured =
                    dyn_cast<VarDecl>(Capture.getCapturedVar()))
              Written.insert(Captured);
        for (const Expr *Init : Lambda->capture_inits())
          Work.push_back({Init, Node, S});
        Work.push_back({Lambda->getBody(), Node, S});
        continue;
      }
      case castaway::EKind::Block: {
        const auto *Block = cast<BlockExpr>(S);
        for (const BlockDecl::Capture &Capture :
             Block->getBlockDecl()->captures())
          if (Capture.isByRef())
            Written.insert(Capture.getVariable());
        Work.push_back({Block->getBody(), Node, S});
        continue;
      }
      case castaway::EKind::Name:
        if (const auto *Local = dyn_cast<VarDecl>(Node.Declared)) {
          const bool Read =
              (Parent.Kind == castaway::EKind::Cast &&
               Parent.Conversion == castaway::EConversion::Load) ||
              // Discarded, `(void)p`: only evaluated.
              (Parent.Kind == castaway::EKind::Cast &&
               Parent.Conversion == castaway::EConversion::ToVoid) ||
              Parent.Kind == castaway::EKind::UnevaluatedOperand ||
              Parent.Kind == castaway::EKind::DeclarationStatement;
          if (!Read)
            Written.insert(Local);
        }
        break;
      CASES_WRAPPER:
      case castaway::EKind::StatementExpression:
      case castaway::EKind::Cast:
      CASES_INITIALIZATION_NO_VALUE:
      case castaway::EKind::Temporary:
      case castaway::EKind::CompoundLiteral:
      CASES_CALL:
      case castaway::EKind::UnevaluatedOperand:
      case castaway::EKind::Member:
      case castaway::EKind::This:
      case castaway::EKind::String:
      case castaway::EKind::Null:
      CASES_OTHER_LEAF:
      case castaway::EKind::Dereference:
      case castaway::EKind::AddressOf:
      case castaway::EKind::Subscript:
      case castaway::EKind::Additive:
      case castaway::EKind::Comma:
      case castaway::EKind::Conditional:
      CASES_ARITHMETIC:
      case castaway::EKind::Statement:
      case castaway::EKind::Dependent:
      case castaway::EKind::SyntacticForm:
      case castaway::EKind::NotClassified:
        break;
      }
      // Through parentheses the parent is what is around them.
      const castaway::CNode ChildParent =
          Node.Kind == castaway::EKind::Paren ? Parent : Node;
      const Stmt *ChildParentStmt =
          Node.Kind == castaway::EKind::Paren ? ParentStmt : S;
      for (const Stmt *Child : childrenOnce(S))
        Work.push_back({Child, ChildParent, ChildParentStmt});
      // The initializers of the declarations of a statement.
      if (Node.Kind == castaway::EKind::DeclarationStatement)
        for (const Decl *D : cast<DeclStmt>(S)->decls())
          if (const auto *Local = dyn_cast<VarDecl>(D); Local && Local->getInit())
            Work.push_back({Local->getInit(), castaway::CNode(), nullptr});
    }
    Found = Cache.try_emplace(Function, std::move(Written)).first;
  }
  return !Found->second.contains(Variable);
}

// ===========================================================================
// Uses (2.2 "Consumption"), a closed list, each step by the table
// ===========================================================================

const Expr *CCastAwayConstAnalysis::boundCall(size_t Index,
                                              std::optional<unsigned> &Parameter) {
  // Up through parentheses and temporaries to the call it is given to.
  for (size_t At = Index; At > 0; --At) {
    const Stmt *Child = Ancestors[At].S;
    const Stmt *Above = parentOf(At);
    if (!Above)
      return nullptr;
    const castaway::CNode Node = Ancestors[At - 1].Node;
    switch (Node.Kind) {
    case castaway::EKind::Paren:
    case castaway::EKind::Temporary:
    case castaway::EKind::BindTemporary:
    case castaway::EKind::DefaultArgument:
      continue;
    case castaway::EKind::Member: {
      // The object of a member call: the base of the member it calls (the
      // effects of the call tell its object).
      const Stmt *Call = parentOf(At - 1);
      bool Arrow = false;
      if (Call && Ancestors[At - 2].Node.Kind == castaway::EKind::FunctionCall &&
          objectOfCall(cast<CallExpr>(Call), Arrow, Context) == Child) {
        Parameter.reset();
        return cast<Expr>(Call);
      }
      return nullptr;
    }
    // The object of an operator member function, or an argument of any
    // kind of call (bindCall).
    case castaway::EKind::FunctionCall:
    case castaway::EKind::Construction:
    case castaway::EKind::New: {
      const CCallBinding Binding = bindCall(cast<Expr>(Above), Context);
      if (Binding.Object == Child) {
        Parameter.reset();
        return cast<Expr>(Above);
      }
      for (const auto &[Value, Index] : Binding.Arguments)
        if (Value == Child) {
          Parameter = Index;
          return cast<Expr>(Above);
        }
      return nullptr;
    }
    default:
      return nullptr;
    }
  }
  return nullptr;
}

bool CCastAwayConstAnalysis::boundToCastAway(size_t Index) {
  std::optional<unsigned> Parameter;
  const Expr *Bound = boundCall(Index, Parameter);
  if (!Bound) {
    // The default argument of a parameter, as written: bound to that very
    // parameter.
    size_t At = Index;
    while (At > 0 && Ancestors[At - 1].Boundary == EBoundary::None &&
           (Ancestors[At - 1].Node.Kind == castaway::EKind::Paren ||
            Ancestors[At - 1].Node.Kind == castaway::EKind::Temporary ||
            Ancestors[At - 1].Node.Kind == castaway::EKind::BindTemporary ||
            Ancestors[At - 1].Node.Kind == castaway::EKind::FullExpression))
      --At;
    if (At == 0 || Ancestors[At - 1].Boundary != EBoundary::Declaration)
      return false;
    const auto *Defaulted =
        dyn_cast_or_null<ParmVarDecl>(Ancestors[At - 1].Declared);
    const FunctionDecl *Function = Defaulted ? functionOf(Defaulted) : nullptr;
    return Function &&
           castsAwayParameter(Function, Defaulted->getFunctionScopeIndex());
  }
  const FunctionDecl *Callee = bindCall(Bound, Context).Callee;
  if (!Callee)
    return false;
  if (!Parameter) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    return Method && Method->isConst() && credited(Method);
  }
  if (castsAwayParameter(Callee, *Parameter))
    return true;
  const std::optional<unsigned> Helper = castHelperParameter(Callee);
  return Helper && *Helper == *Parameter;
}

bool CCastAwayConstAnalysis::boundToReadOnly(size_t Index) {
  std::optional<unsigned> Parameter;
  const Expr *Bound = boundCall(Index, Parameter);
  if (Bound && Parameter &&
      castaway::classify(Bound, Context).Kind == castaway::EKind::FunctionCall)
    if (const FunctionDecl *Callee = cast<CallExpr>(Bound)->getDirectCallee())
      return listedReadOnlyParameter(Callee, *Parameter);
  return false;
}

CCastAwayConstAnalysis::CUse CCastAwayConstAnalysis::useOf(CLevels Levels,
                                                           bool Glvalue) {
  CUse Use;
  // How many loads the walk passed: the site's level k is level k - Shift
  // of what is walked.
  unsigned Shift = 0;
  auto Done = [&](EUse Kind) {
    Use.Kind = Kind;
    if (Kind == EUse::Kept)
      Use.KeptLevels = Levels << Shift;
    return Use;
  };
  for (size_t Index = Ancestors.size() - 1; Index > 0; --Index) {
    const Stmt *Current = Ancestors[Index].S;
    const Stmt *ParentStmt = parentOf(Index);
    if (!ParentStmt || !Current)
      return Done(EUse::Kept);
    const castaway::CNode &Parent = Ancestors[Index - 1].Node;
    switch (Parent.Kind) {
    case castaway::EKind::Paren:
    case castaway::EKind::FullExpression:
    case castaway::EKind::BindTemporary:
    case castaway::EKind::Temporary:
    case castaway::EKind::DefaultArgument:
    case castaway::EKind::DefaultInitializer:
    case castaway::EKind::Selection:
    case castaway::EKind::PseudoObject:
    case castaway::EKind::Rewritten:
    case castaway::EKind::Extension:
    case castaway::EKind::OpaqueValue:
      // Given on as it is, when it is what the wrapper gives.
      if (Parent.Operand != Current)
        return Done(EUse::Kept);
      continue;
    case castaway::EKind::StatementExpression:
      continue;
    case castaway::EKind::SubstitutedParameter:
      return Done(EUse::Kept);
    case castaway::EKind::Cast: {
      const auto *Cast = cast<CastExpr>(ParentStmt);
      switch (Parent.Conversion) {
      case castaway::EConversion::Load:
        if (!Glvalue)
          return Done(EUse::Kept);
        // What is loaded is a copy of the level-1 object; what it points
        // to, a level below, is still without const.
        Levels >>= 1;
        Levels &= ~CLevels(1);
        ++Shift;
        if (!Levels)
          return Done(EUse::Loaded);
        Glvalue = false;
        continue;
      case castaway::EConversion::BitCastLoad:
        // A bit cast reads the bytes of the object it is given: a load of
        // level 1.
        return Done(Glvalue && (Levels & ~levelBit(1)) == 0 ? EUse::Loaded
                                                             : EUse::Kept);
      case castaway::EConversion::ToBoolean:
        return Done(EUse::Tested);
      case castaway::EConversion::PointerToInteger:
        return Done(EUse::ConvertedToInteger);
      case castaway::EConversion::ToVoid:
        return Done(EUse::Discarded);
      case castaway::EConversion::Decay:
        if (Parent.Explicit)
          return Done(EUse::Kept);
        Glvalue = false;
        continue;
      case castaway::EConversion::KeepObject: {
        if (Parent.Explicit &&
            !(Cast->isGLValue() == Glvalue &&
              (Glvalue || isPointerLike(Cast->getType(), Context))))
          return Done(EUse::Kept);
        const CLevels Made = Levels & constLevels(Cast->getType(), Glvalue, Context);
        if (Made && !Parent.Explicit && boundToCastAway(Index - 1))
          return Done(EUse::Kept);
        Levels &= ~constLevels(Cast->getType(), Glvalue, Context);
        if (!Levels)
          return Done(EUse::MadeConst);
        continue;
      }
      case castaway::EConversion::IntegerToPointer:
      case castaway::EConversion::Integral:
      case castaway::EConversion::Null:
      case castaway::EConversion::UserDefined:
      case castaway::EConversion::ToUnion:
      case castaway::EConversion::Numeric:
      case castaway::EConversion::Dependent:
      case castaway::EConversion::NotClassified:
        return Done(EUse::Kept);
      }
      return Done(EUse::Kept);
    }
    case castaway::EKind::Dereference:
      if (Glvalue)
        return Done(EUse::Kept);
      Glvalue = true;
      continue;
    case castaway::EKind::AddressOf:
      if (!Glvalue)
        return Done(EUse::Kept);
      Glvalue = false;
      continue;
    case castaway::EKind::LogicalNot:
      return Done(EUse::Tested);
    case castaway::EKind::Member: {
      if (Parent.Operand != Current || Parent.Arrow == Glvalue)
        return Done(EUse::Kept);
      const auto *Field = dyn_cast<FieldDecl>(Parent.Declared);
      if (!Field)
        // A static member named through it, or the object of a member call
        // that isn't const: the object is used as it is.
        return Done(isa<VarDecl>(Parent.Declared) ? EUse::Discarded
                                                  : EUse::Kept);
      if (Field->getType()->isReferenceType()) {
        // A reference member is read: what it refers to is its own.
        if ((Levels & ~levelBit(1)) == 0)
          return Done(EUse::Loaded);
        return Done(EUse::Kept);
      }
      Glvalue = true;
      continue;
    }
    case castaway::EKind::Subscript:
      if (Parent.Operand != Current || Glvalue)
        return Done(EUse::Kept);
      Glvalue = true;
      continue;
    case castaway::EKind::Comparison:
    case castaway::EKind::Logical:
      return Done(EUse::Tested);
    case castaway::EKind::Comma:
      if (Parent.Operand == Current)
        return Done(EUse::Discarded);
      continue;
    case castaway::EKind::Additive:
      if (Glvalue)
        return Done(EUse::Kept);
      if (!isPointerLike(cast<Expr>(ParentStmt)->getType(), Context))
        return Done(EUse::ConvertedToInteger);
      continue;
    case castaway::EKind::Assignment: {
      if (Parent.Second != Current)
        return Done(EUse::Kept);
      // A field or a variable the option lists as only read.
      llvm::SmallVector<const ValueDecl *, 2> Decls;
      destinationDecls(Parent.Operand, Decls);
      for (const ValueDecl *Destination : Decls) {
        if (const auto *Field = dyn_cast<FieldDecl>(Destination);
            Field && listedReadOnlyField(Field))
          return Done(EUse::ReadOnlyDeclaration);
        // A variable the option lists by name, `__crashreporter_info__`.
        if (const auto *Variable = dyn_cast<VarDecl>(Destination))
          for (const auto &Entry : Facts.ReadOnlyDeclarations)
            if (Entry.Index < 0 && entryNames(Variable, Entry.Name))
              return Done(EUse::ReadOnlyDeclaration);
      }
      return Done(EUse::Kept);
    }
    case castaway::EKind::Conditional:
      if (Parent.Operand != Current && Parent.Second != Current)
        return Done(EUse::Tested);
      continue;
    case castaway::EKind::FunctionCall: {
      const auto *Call = cast<CallExpr>(ParentStmt);
      if (Call->getCallee() == Current)
        return Done(EUse::Kept);
      // `std::as_const` first: clang knows it as a builtin like the moves.
      if (isAsConst(Call)) {
        Levels &= ~constLevels(Call->getType(), true, Context);
        if (!Levels)
          return Done(EUse::MadeConst);
        continue;
      }
      if (isRecognisedMoveOrForward(Call) && Call->getNumArgs() >= 1 &&
          Call->getArg(0) == Current)
        continue;
      // `std::addressof` and its builtin, a peeling spelling: as `&`.
      if (isAddressOf(Call) && Glvalue && Call->getArg(0) == Current) {
        Glvalue = false;
        continue;
      }
      if (boundToReadOnly(Index))
        return Done(EUse::ReadOnlyDeclaration);
      return Done(EUse::Kept);
    }
    case castaway::EKind::InitList:
    case castaway::EKind::ParenListInit: {
      // A field of a record listed as only read (aggregateMembers: which
      // field each element initializes).
      llvm::SmallVector<std::pair<const Expr *, const FieldDecl *>, 8> Members;
      aggregateMembers(cast<Expr>(ParentStmt), Parent, Context, Members);
      for (const auto &[Element, Field] : Members)
        if (Element == Current && listedReadOnlyField(Field))
          return Done(EUse::ReadOnlyDeclaration);
      return Done(EUse::Kept);
    }
    case castaway::EKind::Statement: {
      // The value of a statement expression: its last statement.
      if (Index >= 2 &&
          Ancestors[Index - 2].Boundary == EBoundary::None &&
          Ancestors[Index - 2].Node.Kind ==
              castaway::EKind::StatementExpression &&
          Ancestors[Index - 2].Node.Operand == Current)
        continue;
      // A condition (converted before it is one), or a statement that only
      // evaluates it.
      if (Parent.Operand == Current)
        return Done(EUse::Kept);
      return Done(EUse::Discarded);
    }
    case castaway::EKind::Return:
      if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Body))
        Use.ReturnedFrom = Function;
      return Done(EUse::Kept);
    // Anything else keeps it: initialized, given, stored, computed with
    // through a pointer it can't be told.
    case castaway::EKind::DeclarationStatement:
    case castaway::EKind::ArrayInitLoop:
    case castaway::EKind::Coreturn:
    case castaway::EKind::Throw:
    case castaway::EKind::InitializerList:
    case castaway::EKind::New:
    case castaway::EKind::CompoundAssignment:
    case castaway::EKind::DesignatedUpdate:
    case castaway::EKind::CompoundLiteral:
    case castaway::EKind::Construction:
    case castaway::EKind::InheritedConstruction:
    case castaway::EKind::ObjCMessage:
    case castaway::EKind::ObjCLiteral:
    case castaway::EKind::Name:
    case castaway::EKind::This:
    case castaway::EKind::String:
    case castaway::EKind::Null:
    CASES_OTHER_LEAF:
    case castaway::EKind::Multiplicative:
    case castaway::EKind::Shift:
    case castaway::EKind::Bitwise:
    case castaway::EKind::Increment:
    case castaway::EKind::UnaryArithmetic:
    case castaway::EKind::RealImaginary:
    case castaway::EKind::PointerToMember:
    case castaway::EKind::Vector:
    case castaway::EKind::Atomic:
    case castaway::EKind::OffsetOf:
    case castaway::EKind::Suspension:
    case castaway::EKind::Destruction:
    case castaway::EKind::EvaluatedQuery:
    case castaway::EKind::UnevaluatedOperand:
    case castaway::EKind::Lambda:
    case castaway::EKind::Block:
    case castaway::EKind::Dependent:
    case castaway::EKind::SyntacticForm:
    case castaway::EKind::NotClassified:
      return Done(EUse::Kept);
    }
  }
  return Done(EUse::Kept);
}

void CCastAwayConstAnalysis::destinationDecls(
    const Expr *E, llvm::SmallVectorImpl<const ValueDecl *> &Decls) {
  for (int Depth = 0; E && Depth < 64; ++Depth) {
    const castaway::CNode Node = castaway::classify(E, Context);
    switch (Node.Kind) {
    case castaway::EKind::Paren:
      E = Node.Operand;
      continue;
    case castaway::EKind::Cast:
      // Through the conversions that keep designating it (implicit ones).
      if (!Node.Explicit && Node.Conversion == castaway::EConversion::KeepObject) {
        E = Node.Operand;
        continue;
      }
      return;
    case castaway::EKind::Name:
    case castaway::EKind::Member:
      Decls.push_back(Node.Declared);
      return;
    case castaway::EKind::Conditional:
      destinationDecls(Node.Operand, Decls);
      E = Node.Second;
      continue;
    case castaway::EKind::Comma:
      E = Node.Second;
      continue;
    default:
      return;
    }
  }
}

// ===========================================================================
// Uses (2.2 "Consumption"), a closed list
// ===========================================================================

bool CCastAwayConstAnalysis::listedReadOnlyParameter(
    const FunctionDecl *Function, unsigned Index) const {
  for (const auto &Entry : Facts.ReadOnlyDeclarations)
    if ((Entry.Index < 0 || static_cast<unsigned>(Entry.Index) == Index) &&
        entryNames(Function, Entry.Name))
      return true;
  return false;
}

bool CCastAwayConstAnalysis::listedReadOnlyFieldParameter(
    const FieldDecl *Field, unsigned Index) const {
  for (const auto &Entry : Facts.ReadOnlyDeclarations)
    if ((Entry.Index < 0 || static_cast<unsigned>(Entry.Index) == Index) &&
        StringRef(Entry.Name).contains("::") && entryNames(Field, Entry.Name))
      return true;
  return false;
}

/// The field a call goes through, \p Call's callee being a member that holds
/// the function's pointer (`_L.m_fLookup(...)`, `(*_L.m_fLookup)(...)`), or
/// null.
static const FieldDecl *calledField(const Expr *Call) {
  const auto *Made = dyn_cast_or_null<CallExpr>(Call);
  const Expr *Callee = Made ? Made->getCallee() : nullptr;
  for (int Depth = 0; Callee && Depth < 4; ++Depth) {
    Callee = Callee->IgnoreParenImpCasts();
    if (const auto *Star = dyn_cast<UnaryOperator>(Callee);
        Star && Star->getOpcode() == UO_Deref) {
      Callee = Star->getSubExpr();
      continue;
    }
    break;
  }
  const auto *Member = dyn_cast_or_null<MemberExpr>(Callee);
  return Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
}

bool CCastAwayConstAnalysis::listedReadOnlyField(const FieldDecl *Field) const {
  for (const auto &Entry : Facts.ReadOnlyDeclarations)
    if (Entry.Index < 0 && StringRef(Entry.Name).contains("::") &&
        entryNames(Field, Entry.Name))
      return true;
  return false;
}

const RecordDecl *
CCastAwayConstAnalysis::entryRecord(StringRef Qualifier) const {
  auto [Found, Inserted] = Facts.EntryRecords.try_emplace(Qualifier, nullptr);
  if (!Inserted)
    return Found->second;
  if (Qualifier.starts_with("::"))
    Qualifier = Qualifier.drop_front(2);
  llvm::SmallVector<StringRef, 4> Parts;
  Qualifier.split(Parts, "::");
  const DeclContext *Scope = Context.getTranslationUnitDecl();
  const RecordDecl *Record = nullptr;
  for (StringRef Part : Parts) {
    Record = nullptr;
    if (!Scope || Part.empty())
      break;
    const NamedDecl *Named = nullptr;
    for (const NamedDecl *Candidate :
         snapshotOf(Scope->lookup(&Context.Idents.get(Part))))
      if (isa<NamespaceDecl, RecordDecl, TypedefNameDecl>(Candidate)) {
        Named = Candidate;
        break;
      }
    Scope = nullptr;
    if (!Named)
      break;
    if (const auto *Namespace = dyn_cast<NamespaceDecl>(Named)) {
      Scope = Namespace;
      continue;
    }
    if (const auto *Typedef = dyn_cast<TypedefNameDecl>(Named))
      Record = Typedef->getUnderlyingType()->getAsRecordDecl();
    else
      Record = cast<RecordDecl>(Named);
    if (Record) {
      if (const RecordDecl *Definition = Record->getDefinition())
        Record = Definition;
      Scope = Record;
    }
  }
  Found->second =
      Record ? cast<RecordDecl>(Record->getCanonicalDecl()) : nullptr;
  return Found->second;
}

bool CCastAwayConstAnalysis::entryNames(const NamedDecl *D,
                                        StringRef Name) const {
  if (namedAs(D, Name))
    return true;
  // Decision 14: the qualifier may name the record through a typedef or an
  // alias (`z_stream::next_in` for `z_stream_s::next_in`).
  const size_t Split = Name.rfind("::");
  if (!D || Split == StringRef::npos || Split == 0 ||
      !D->getDeclName().isIdentifier() || D->getName() != Name.substr(Split + 2))
    return false;
  const auto *Parent = dyn_cast<RecordDecl>(D->getDeclContext());
  if (!Parent)
    return false;
  const RecordDecl *Record = entryRecord(Name.substr(0, Split));
  return Record && Record == Parent->getCanonicalDecl();
}

static StringRef useName(CCastAwayConstAnalysis::EUse Use) {
  using EUse = CCastAwayConstAnalysis::EUse;
  switch (Use) {
  case EUse::Loaded:
    return "loaded";
  case EUse::Tested:
    return "tested";
  case EUse::MadeConst:
    return "made-const-again";
  case EUse::Discarded:
    return "discarded";
  case EUse::Offset:
    return "offset";
  case EUse::ConvertedToInteger:
    return "converted-to-integer";
  case EUse::ReadOnlyDeclaration:
    return "read-only-declaration";
  case EUse::Kept:
    return "kept";
  }
  return "kept";
}

static StringRef rootName(CCastAwayConstAnalysis::ERoot Kind) {
  using ERoot = CCastAwayConstAnalysis::ERoot;
  switch (Kind) {
  case ERoot::Declaration:
    return "declaration";
  case ERoot::This:
    return "this";
  case ERoot::StringLiteral:
    return "string-literal";
  case ERoot::ConstTemporary:
    return "const-temporary";
  case ERoot::Call:
    return "call";
  case ERoot::Integer:
    return "integer";
  case ERoot::Constant:
    return "constant";
  case ERoot::Narrow:
    return "narrow";
  case ERoot::Other:
    return "other";
  }
  return "other";
}

// ===========================================================================
// Verdicts (2.2 "Verdict at the root"), a closed table
// ===========================================================================

bool CCastAwayConstAnalysis::justified(const CRoot &Root, unsigned Level,
                                       const CSite &Site, const CUse &Use,
                                       std::string &Reason) const {
  // What a depth cut-off stopped at is unknown.
  if (Root.CutOff)
    return false;
  // An object declared const, a string literal, a const temporary: reported
  // whatever is annotated.
  if (Level == 1 && Root.Level == 0 &&
      (Root.ConstObject || Root.Kind == ERoot::StringLiteral ||
       Root.Kind == ERoot::ConstTemporary))
    return false;
  const unsigned At = Root.Level + Level - 1;
  // A view without const of a pointer or integer declared so, its own
  // object: what is stored through it wouldn't be judged (decision 9).
  if (At == 0 && Root.Kind == ERoot::Declaration && declaredSlot(Root.Decl))
    return false;
  if (Root.Kind == ERoot::Constant) {
    Reason = "constant";
    return true;
  }
  if (Root.Kind == ERoot::Narrow) {
    Reason = "narrower-than-a-pointer";
    return true;
  }
  // What a local reference declared so is bound to: the explicit opt-out, read
  // as the names rule of malterlib-actor-phase reads it (R443).
  if (Site.Kind == ESite::Store && Level == 1 && Root.Kind != ERoot::Integer &&
      flow::localUnconstReference(Site.Stored)) {
    Reason = "declared";
    return true;
  }
  // The cast helper's own removal, handed to its caller (2.3.5): returned
  // from a function whose result is declared a part of that very parameter.
  if (Root.Kind == ERoot::Declaration && Use.ReturnedFrom &&
      (Site.Kind == ESite::Cast || Site.Kind == ESite::CastHelper))
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Root.Decl))
      if (const std::optional<unsigned> Helper =
              castHelperParameter(Use.ReturnedFrom);
          Helper && functionOf(Parameter) == Use.ReturnedFrom &&
          Parameter->getFunctionScopeIndex() == *Helper) {
        Reason = "handed-to-caller";
        return true;
      }
  // Declared so, at a level its type covers.
  if (Root.Kind == ERoot::Declaration && Root.Decl && !Root.SaysNothing &&
      credited(Root.Decl)) {
    const QualType Type = Root.Decl->getType();
    if (isIntegerType(Type) ||
        (At >= 1 && At <= levelCount(Type, Context))) {
      Reason = "declared";
      return true;
    }
  }
  // An integer declared so itself, never a reference to one (after the
  // second audit).
  if (Root.Kind == ERoot::Integer &&
      (declaredInteger(Root.Decl) || Root.AddressSpaceLoad)) {
    Reason = "declared";
    return true;
  }
  if (Root.Kind == ERoot::This && Root.Function && At == 1 &&
      credited(Root.Function)) {
    Reason = "declared";
    return true;
  }
  // A place the function holds without const: level 1 only.
  if (Level == 1 && Root.Kind != ERoot::Integer &&
      Root.Kind != ERoot::StringLiteral && !Root.ConstObject &&
      !Root.ObjectType.isNull() && !isConst(Root.ObjectType, Context)) {
    Reason = "place";
    return true;
  }
  return false;
}

std::string CCastAwayConstAnalysis::reportText(const CRoot &Root,
                                               const CSite &Site,
                                               unsigned Level) const {
  const bool Refers = Root.Decl && Root.Decl->getType()->isReferenceType() &&
                      Root.Level == 1;
  const std::string Points = Refers ? "refers" : "points";
  const std::string Holder = name(dyn_cast_or_null<NamedDecl>(Body));
  // A view without const of a declared slot (decision 9): the same words
  // wherever it is made, so a formation reported twice reads once.
  if (Root.Kind == ERoot::Declaration && Root.Level == 0 &&
      !Root.ConstObject && declaredSlot(Root.Decl))
    return declaredViewText(Root.Decl);
  // Level two through a by-value pointer member: what the member points to
  // (after the first audit).
  const bool ThroughMember = Root.ViaMember && Level >= 2 && !Root.CutOff;
  if (Site.Kind == ESite::Argument || Site.Kind == ESite::Object) {
    std::string Text =
        Site.Kind == ESite::Argument
            ? (Site.Parameter->getDeclName()
                   ? name(Site.Parameter)
                   // An unnamed one (a builtin's, a declaration's without
                   // names): by its place.
                   : "parameter " +
                         std::to_string(Site.Parameter->getFunctionScopeIndex() +
                                        1)) +
                  " of " + name(Site.Callee) +
                  " is declared DMibCastsAwayConst, so what is given to it may "
                  "be changed, but here it is given "
            : name(Site.Callee) +
                  " is declared DMibCastsAwayConst, so the object it is called "
                  "on may be changed, but here it is called on ";
    if (ThroughMember)
      return Text + "what " + name(Root.ViaMember) + " points to, which " +
             Holder + " has as const: declare " + name(Root.ViaMember) +
             " DMibCastsAwayConst too, or give what may be changed";
    if (Root.Level == 0 && Root.ConstObject && Root.Decl)
      return Text + name(Root.Decl) + ", which is declared const";
    switch (Root.Kind) {
    case ERoot::StringLiteral:
      return Text + "a string literal";
    case ERoot::ConstTemporary:
      return Text + "a temporary made const";
    case ERoot::This:
      return Text + "the object " + name(Root.Function) +
             " is called on, which it has as const: declare " +
             name(Root.Function) +
             " DMibCastsAwayConst too, or give what may be changed";
    case ERoot::Call:
      return Text + "what " + name(Root.Function) +
             " returns, which isn't declared to be a part of what it is "
             "given (DMibReturnsPart): declare it so, or give what may be "
             "changed";
    case ERoot::Integer:
      if (Root.SeveralPointers)
        return Text + "an integer made from more than one pointer, so what "
                      "it points to can't be told: give what may be changed";
      return Text + (Root.Decl ? name(Root.Decl) : std::string("an integer")) +
             ", an integer that isn't declared to hold a pointer "
             "(DMibCastsAwayConst): declare it so, or give what may be "
             "changed";
    case ERoot::Declaration:
      // The parameter of a copy or move the compiler made, which no one can
      // declare so.
      if (const auto *Parameter = dyn_cast<ParmVarDecl>(Root.Decl);
          Parameter && !Parameter->getDeclName() && Body && Body->isImplicit())
        return Text + "what the implicit " +
               name(dyn_cast<NamedDecl>(Body)) +
               " copies from, which it has as const: write it out with its "
               "parameter declared DMibCastsAwayConst, or give what may be "
               "changed";
      return Text + "what " + name(Root.Decl) + " " + Points + " to, which " +
             Holder + " has as const: declare " + name(Root.Decl) +
             " DMibCastsAwayConst too, or give what may be changed";
    default:
      return Text + "what can't be told to allow it: give what may be changed";
    }
  }
  if (ThroughMember)
    return "const is taken away here from what " + name(Root.ViaMember) +
           " points to, which it may have been given as const; take the "
           "const away where it is given its value, or declare " +
           name(Root.ViaMember) + " DMibCastsAwayConst";
  if (Root.Level == 0 && Root.ConstObject && Root.Decl)
    return "const is taken away here from " + name(Root.Decl) +
           ", which is declared const, so changing it through what is made "
           "here is undefined; declare it without const, or keep the const";
  if (Root.Kind == ERoot::StringLiteral)
    return "const is taken away here from a string literal, which can't be "
           "changed; copy it into an array first";
  if (Root.Kind == ERoot::ConstTemporary)
    return "const is taken away here from a temporary made const for a "
           "reference to const, which can't be changed; give a variable";
  if (Site.Kind == ESite::VariableArguments)
    return "a pointer to const is given here to the C variable arguments of " +
           (Site.Callee || !Site.CalleeField
                ? name(Site.Callee)
                : "the function '" +
                      Site.CalleeField->getQualifiedNameAsString() +
                      "' points to") +
           ", which read it back without const; give a pointer to non-const, "
           "or declare a parameter";
  if (Site.Kind == ESite::MemoryCopy || Site.Kind == ESite::BitCast)
    return "the bytes of a pointer to const are copied here into " +
           (Site.Stored ? name(Site.Stored) : std::string("a pointer")) +
           ", a pointer to non-const; copy into a pointer to const";
  switch (Root.Kind) {
  case ERoot::This:
    return "const is taken away here from the object " + name(Root.Function) +
           " is called on, which its callers may have as const; declare the "
           "member that changes mutable, or " +
           name(Root.Function) +
           " DMibCastsAwayConst so that callers call it only on what may be "
           "changed";
  case ERoot::Call:
    return "const is taken away here from what " + name(Root.Function) +
           " returns, which isn't declared to be a part of what it is given "
           "(DMibReturnsPart), so what it is can't be told; declare it so, or "
           "keep the const";
  case ERoot::Integer:
    if (Root.SeveralPointers)
      return "a pointer to non-const is made here from an integer made from "
             "more than one pointer, so what it points to can't be told; make "
             "it from one pointer, or keep the const";
    return "a pointer to non-const is made here from " +
           (Root.Decl ? name(Root.Decl) : std::string("an integer")) +
           ", an integer that isn't declared to hold one (DMibCastsAwayConst), "
           "so what it points to may be const; declare " +
           (Root.Decl ? name(Root.Decl) : std::string("it")) +
           " so, or make the pointer where the integer is made";
  case ERoot::Declaration:
    // A copy a lambda captured, which its call operator has as const.
    if (Root.Level == 0 && Root.Captured)
      return "const is taken away here from " + name(Root.Decl) +
             ", a copy the lambda captured, which its call operator has as "
             "const; declare the lambda mutable, or keep the const";
    if (isa<ParmVarDecl>(Root.Decl) && !Root.Captured)
      return "const is taken away here from what " + name(Root.Decl) + " " +
             Points +
             " to, which its callers may give as const; declare " +
             name(Root.Decl) +
             " DMibCastsAwayConst so that they give only what may be changed, "
             "or keep the const";
    return "const is taken away here from what " + name(Root.Decl) + " " +
           Points +
           " to, which it may have been given as const; take the const away "
           "where it is given its value, or declare " +
           name(Root.Decl) + " DMibCastsAwayConst";
  default:
    return "const is taken away here from what can't be told to allow it; "
           "take the const away where what is changed is held without const, "
           "or keep the const";
  }
}

void CCastAwayConstAnalysis::judge(const CSite &Site, const CRoots &Roots,
                                   CLevels Levels) {
  static constexpr StringRef SiteNames[] = {
      "cast",     "cast-helper", "integer-to-pointer", "bit-cast",
      "memcpy",   "c-varargs",   "argument",           "object",
      "store",    "c-implicit-conversion", "declared-view"};
  const StringRef Kind = SiteNames[static_cast<unsigned>(Site.Kind)];
  if (!Levels) {
    list(Site.E, Site.Loc, Site.Operand, Kind, "not-a-site", "no-const-taken");
    return;
  }
  CUse Use;
  if (Site.Consumable) {
    Use = useOf(Levels, Site.Glvalue);
    if (Use.Kind != EUse::Kept) {
      list(Site.E, Site.Loc, Site.Operand, Kind, "consumed",
           useName(Use.Kind));
      return;
    }
    // Only the levels kept are judged: a load consumed level 1 (STOP 8),
    // a conversion to const the levels it made const.
    if (Use.KeptLevels)
      Levels &= Use.KeptLevels;
  }
  std::string Outcome;
  bool Reported = false;
  for (const CRoot &Root : Roots) {
    std::string Reasons;
    bool RootReported = false;
    // Through an integer, at a call or into a declaration (after the first
    // audit): the levels the root's own type has const, as the function
    // holds it; nothing is taken away where it has none. A declared slot's
    // own level stays: a view of it is formed (decision 9).
    CLevels RootLevels = Levels;
    const bool Typed = !Root.CutOff && Root.Kind != ERoot::Integer &&
                       Root.Kind != ERoot::Constant &&
                       Root.Kind != ERoot::Narrow &&
                       (!Root.ObjectType.isNull() ||
                        Root.Kind == ERoot::StringLiteral ||
                        Root.Kind == ERoot::ConstTemporary);
    if (Root.AtRoot || Site.Kind == ESite::Argument ||
        Site.Kind == ESite::Object || Site.Kind == ESite::Store) {
      if (Typed) {
        CLevels Own = rootConstLevels(Root);
        if (Root.Kind == ERoot::Declaration && Root.Level == 0 &&
            declaredSlot(Root.Decl))
          Own |= levelBit(1);
        RootLevels &= Own;
      } else if (Site.IntegerTarget)
        RootLevels &= levelBit(1);
    }
    if (!RootLevels) {
      Outcome += (Outcome.empty() ? "" : ",") +
                 ("justified:" + rootName(Root.Kind) + ":no-const-at-root").str();
      continue;
    }
    for (unsigned Level = 1; Level <= MaxLevel; ++Level) {
      if (!(RootLevels & levelBit(Level)))
        continue;
      std::string Reason;
      if (justified(Root, Level, Site, Use, Reason)) {
        if (Reasons.find(Reason) == std::string::npos)
          Reasons += (Reasons.empty() ? "" : "+") + Reason;
        continue;
      }
      RootReported = true;
      Check->report(Site.Loc, reportText(Root, Site, Level), SM, Site.Note);
      Outcome += (Outcome.empty() ? "" : ",") + ("reported:" +
                 rootName(Root.Kind) + "@" + std::to_string(Level)).str();
      break;
    }
    Reported = Reported || RootReported;
    if (!RootReported)
      Outcome += (Outcome.empty() ? "" : ",") +
                 ("justified:" + rootName(Root.Kind) + ":" + Reasons).str();
  }
  list(Site.E, Site.Loc, Site.Operand, Kind,
       Reported ? "reported" : "justified", Outcome);
}

// ===========================================================================
// Sites (2.2 "Sites"), each reached by the class of its node
// ===========================================================================

void CCastAwayConstAnalysis::judgeConversion(const CastExpr *Cast,
                                             const castaway::CNode &Node) {
  if (Cast->getType().isNull())
    return;
  const Expr *Operand = Node.Operand;
  const SourceLocation Loc = Cast->getBeginLoc();
  // Not in code the check doesn't analyse: a system header's body (§5.7).
  if (inSystemHeader(Loc))
    return;
  // The casts that can take const away by their syntax: a const_cast, a
  // C-style or functional cast; and in C an implicit conversion (decision 6).
  const bool ConstCast = Node.Syntax == castaway::ECastSyntax::Const;
  const bool Removing = ConstCast ||
                        Node.Syntax == castaway::ECastSyntax::CStyle ||
                        Node.Syntax == castaway::ECastSyntax::Functional;
  const bool Glvalue = Removing && Cast->isGLValue();
  // A translation unit that doesn't compile: its casts that change
  // qualifiers are listed, judged nowhere (§5.6).
  if (Uncompilable) {
    if (!Removing || Check->DebugSites.empty() ||
        SM.isInSystemHeader(SM.getExpansionLoc(Cast->getBeginLoc())))
      return;
    const QualType From = Operand->getType();
    const QualType To = Cast->getType();
    const bool WrittenGlvalue =
        cast<ExplicitCastExpr>(Cast)->getTypeAsWritten()->isReferenceType();
    bool Changes = ConstCast;
    if (!Changes && !From.isNull() && !To.isNull() &&
        (WrittenGlvalue || (isPointerLike(From, Context) && isPointerLike(To, Context)))) {
      const CLevelChange Change = levelChange(From, To, WrittenGlvalue, Context);
      Changes = Change.Const || Change.Volatile || Change.UnsafeAdd;
    }
    if (Changes)
      list(Cast, Cast->getBeginLoc(), Operand, "cast", "not-judged",
           "translation-unit-has-errors");
    return;
  }
  switch (Node.Conversion) {
  case castaway::EConversion::IntegerToPointer:
    if (!Node.Explicit)
      return;
    // A pointer into a non-default address space (a thread's segment, an
    // offset into it): no object of the program's own address space, no
    // site.
    if (nonDefaultAddressSpace(Cast->getType()))
      return;
    // The cast of an integer parameter declared DMibUncheckedAddress in its
    // own function's body (`fg_UncheckedAddress`): the platform layer's
    // explicit conversion of an address whose origin isn't followed, no site.
    // Only the parameter itself, never through a capture.
    if (const auto *Reference =
            dyn_cast<DeclRefExpr>(Operand->IgnoreParenImpCasts());
        Reference && !Reference->refersToEnclosingVariableOrCapture()) {
      if (const auto *Parameter = dyn_cast<ParmVarDecl>(Reference->getDecl());
          Parameter && isIntegerType(Parameter->getType()) &&
          uncheckedAddressParameter(Parameter)) {
        list(Cast, Loc, Operand, "integer-to-pointer", "not-a-site",
             "unchecked-address");
        return;
      }
    }
    break;
  case castaway::EConversion::BitCastLoad:
    if (Node.Syntax != castaway::ECastSyntax::BuiltinBitCast)
      return;
    break;
  case castaway::EConversion::KeepObject:
    // In C an implicit conversion between pointers can drop const (decision
    // 6); in C++ it can't.
    if (!Node.Explicit) {
      if (!Context.getLangOpts().CPlusPlus &&
          isPointerLike(Operand->getType(), Context) && isPointerLike(Cast->getType(), Context)) {
        const CLevelChange Change =
            levelChange(Operand->getType(), Cast->getType(), false, Context);
        if (Change.Const || Change.Volatile || Change.AddBelow)
          judgeImplicit(cast<ImplicitCastExpr>(Cast));
      }
      return;
    }
    if (!Removing)
      return;
    break;
  case castaway::EConversion::Dependent:
  case castaway::EConversion::Load:
  case castaway::EConversion::Decay:
  case castaway::EConversion::PointerToInteger:
  case castaway::EConversion::Integral:
  case castaway::EConversion::Null:
  case castaway::EConversion::ToBoolean:
  case castaway::EConversion::ToVoid:
  case castaway::EConversion::UserDefined:
  case castaway::EConversion::ToUnion:
  case castaway::EConversion::Numeric:
  case castaway::EConversion::NotClassified:
    if (!Removing)
      return;
    break;
  }
  // A template's pattern is judged per instantiation; listed so that every
  // const_cast is accounted for.
  if (Cast->isInstantiationDependent()) {
    // Also a C-style or functional cast whose dependent types already show
    // it takes const away, which `-Wcast-qual` reports on the pattern.
    bool Listed = ConstCast;
    if (!Listed && Removing && !Cast->getType().isNull() &&
        !Operand->getType().isNull()) {
      const bool WrittenGlvalue = cast<ExplicitCastExpr>(Cast)
                                      ->getTypeAsWritten()
                                      ->isReferenceType();
      if (WrittenGlvalue || (isPointerLike(Operand->getType(), Context) &&
                             isPointerLike(Cast->getType(), Context))) {
        const CLevelChange Change = levelChange(
            Operand->getType(), Cast->getType(), WrittenGlvalue, Context);
        Listed = Change.Const || Change.Volatile || Change.UnsafeAdd;
      }
    }
    if (Listed)
      list(Cast, Loc, Operand, "cast", "not-judged", "template-pattern");
    return;
  }
  const bool Integer = Node.Conversion == castaway::EConversion::IntegerToPointer;
  const bool BitCast = Node.Syntax == castaway::ECastSyntax::BuiltinBitCast;
  if (!Integer && !BitCast && !Glvalue &&
      !(isPointerLike(Operand->getType(), Context) && isPointerLike(Cast->getType(), Context))) {
    if (ConstCast)
      list(Cast, Loc, Operand, "cast", "not-a-site", "not-a-pointer");
    return;
  }
  const CLevelChange Change =
      Integer || BitCast
          ? CLevelChange()
          : levelChange(Operand->getType(), Cast->getType(), Glvalue, Context);
  const char *Kind = Integer ? "integer-to-pointer" : BitCast ? "bit-cast"
                                                               : "cast";
  const bool Changes = Change.Const || Change.Volatile || Change.UnsafeAdd ||
                       !Change.Unclassified.isNull();
  if (!Integer && !BitCast && !Changes) {
    if (ConstCast)
      list(Cast, Loc, Operand, Kind, "not-a-site", "no-const-taken");
    return;
  }
  // A template's pattern, judged per instantiation; or an instantiation
  // that an explicit instantiation definition in another file makes, judged
  // there.
  if (StringRef Reason = "template-pattern"; inPattern(&Reason)) {
    list(Cast, Loc, Operand, Kind, "not-judged", Reason);
    return;
  }
  if (Unevaluated) {
    list(Cast, Loc, Operand, Kind, "not-judged", "unevaluated");
    return;
  }
  if (BitCast) {
    judgeBitCast(Cast, Operand, Cast->getType());
    return;
  }
  CSite Site;
  Site.E = Cast;
  Site.Loc = reportAt(Loc, &Site.Note);
  Site.Operand = Operand;
  Site.Consumable = true;
  if (Integer) {
    // Site 3: a pointer to non-const made from an integer.
    Site.Kind = ESite::IntegerToPointer;
    const CLevels Levels = nonConstLevels(Cast->getType(), false, Context);
    if (!Levels) {
      list(Cast, Site.Loc, Operand, Kind, "not-a-site", "points-to-const");
      return;
    }
    // On through the integer to the roots it is made from, each judged at
    // the levels its own type has const (one walk, after the first audit).
    CRoots Roots;
    integerRoots(Operand, Roots);
    judge(Site, Roots, Levels);
    return;
  }
  Site.Kind = ESite::Cast;
  Site.Glvalue = Glvalue;
  // A type the table doesn't classify at one of its levels: what is taken
  // away there can't be told (after the fourth audit).
  if (!Change.Unclassified.isNull()) {
    Check->report(Site.Loc,
                 "the type '" + Change.Unclassified.getAsString() +
                     "' at a level of this conversion is one the check "
                     "doesn't analyse, so whether const is taken away from "
                     "what it holds can't be told; keep it out of the "
                     "conversion",
                 SM, Site.Note);
    list(Cast, Site.Loc, Operand, Kind, "reported",
         "reported:not-classified-type");
    return;
  }
  if (Change.Const) {
    CRoots Roots;
    castOperandRoots(Operand, Glvalue, Roots);
    judge(Site, Roots, Change.Const);
  }
  if (Change.UnsafeAddLevels)
    judgeUnsafeAdd(Site, Change.UnsafeAddLevels, Kind);
  else if (!Change.Const && Change.Volatile)
    list(Cast, Site.Loc, Operand, Kind, "not-a-site", "volatile-only");
}

void CCastAwayConstAnalysis::judgeUnsafeAdd(const CSite &Site, CLevels Levels,
                                            StringRef Kind) {
  // Whatever the operand's root: what is made is a view through which a
  // pointer to const is stored as one to non-const.
  const CUse Use = useOf(Levels, Site.Glvalue);
  if (Use.Kind != EUse::Kept) {
    list(Site.E, Site.Loc, Site.Operand, Kind, "consumed",
         ("adds-const-below:" + useName(Use.Kind)).str());
    return;
  }
  Check->report(Site.Loc,
               "const is added here below a level that isn't const, through "
               "which a pointer to const can be stored where a pointer to "
               "non-const is read back; make the levels above it const too, "
               "or keep the type",
               SM, Site.Note);
  list(Site.E, Site.Loc, Site.Operand, Kind, "reported",
       "reported:adds-const-below");
}

void CCastAwayConstAnalysis::judgeImplicit(const ImplicitCastExpr *Cast) {
  const Expr *Operand = Cast->getSubExpr();
  const SourceLocation Loc = Cast->getBeginLoc();
  if (inSystemHeader(Loc))
    return;
  const CLevelChange Change =
      levelChange(Operand->getType(), Cast->getType(), false, Context);
  static constexpr StringRef Kind = "c-implicit-conversion";
  if (Unevaluated) {
    list(Cast, Loc, Operand, Kind, "not-judged", "unevaluated");
    return;
  }
  // Judged like the cast it stands for.
  CSite Site;
  Site.Kind = ESite::ImplicitConversion;
  Site.E = Cast;
  Site.Loc = reportAt(Loc, &Site.Note);
  Site.Operand = Operand;
  Site.Consumable = true;
  if (Change.Const) {
    CRoots Roots;
    pointerRoots(Operand, Roots);
    judge(Site, Roots, Change.Const);
  }
  if (Change.UnsafeAddLevels)
    judgeUnsafeAdd(Site, Change.UnsafeAddLevels, Kind);
  if (!Change.Const && !Change.UnsafeAddLevels)
    list(Cast, Site.Loc, Operand, Kind, "not-a-site",
         Change.AddBelow ? "adds-const-below-safely" : "volatile-only");
}

void CCastAwayConstAnalysis::argumentRoots(const Expr *Argument,
                                           QualType Type, CRoots &Roots) {
  const llvm::SaveAndRestore<const VarDecl *> Named(
      SaysItself, flow::localDeclaredUnconst(Argument));
  if (Type->isReferenceType())
    objectRoots(Argument, Roots);
  else if (isPointerLike(Type, Context))
    pointerRoots(Argument, Roots);
  else
    integerRoots(Argument, Roots);
}

void CCastAwayConstAnalysis::judgeArgument(const Expr *Argument,
                                           const ParmVarDecl *Parameter,
                                           const FunctionDecl *Callee,
                                           const Expr *Call) {
  const QualType Type = Parameter->getType();
  CSite Site;
  Site.Kind = ESite::Argument;
  Site.E = Argument;
  Site.Operand = Argument;
  Site.Parameter = Parameter;
  Site.Callee = Callee;
  // A default argument is judged where it is written.
  const castaway::CNode Node = castaway::classify(Argument, Context);
  if (Node.Kind == castaway::EKind::DefaultArgument) {
    Site.Loc = reportAt(Node.Operand->getBeginLoc(), &Site.Note);
    Site.Operand = Node.Operand;
  } else
    Site.Loc = reportAt(Argument->getBeginLoc(), &Site.Note);
  if (Site.Loc.isInvalid())
    Site.Loc = reportAt(Call->getBeginLoc(), &Site.Note);
  CRoots Roots;
  argumentRoots(Argument, Type, Roots);
  // An integer holds a pointer: every level, judged at each root's own.
  if (isIntegerType(Type)) {
    Site.IntegerTarget = true;
    judge(Site, Roots, AllLevels);
    return;
  }
  judge(Site, Roots, constLevels(Type, false, Context));
}

void CCastAwayConstAnalysis::judgeStore(const ValueDecl *Stored,
                                        const Expr *Value, SourceLocation At,
                                        const Expr *Anchor, bool Compound,
                                        bool Assigned) {
  (void)Anchor;
  if (inSystemHeader(At) || Value->isInstantiationDependent() || inPattern())
    return;
  CSite Site;
  Site.Kind = ESite::Store;
  Site.E = Value;
  Site.Loc = reportAt(At, &Site.Note);
  Site.Operand = Value;
  Site.Stored = Stored;
  QualType Type = Stored->getType();
  if (const auto *Function = dyn_cast<FunctionDecl>(Stored))
    Type = Function->getReturnType();
  // An assignment through a reference stores into what it refers to.
  if (Assigned)
    Type = Type.getNonReferenceType();
  CRoots Roots;
  if (Compound && isIntegerType(Type)) {
    // A compound assignment stores `itself op value` (after the first
    // audit): the declaration itself is one more operand.
    CIntegerAlternatives Left;
    CIntegerTerms Itself;
    CRoot Root;
    Root.Kind = ERoot::Integer;
    Root.Decl = Stored;
    Root.E = Anchor;
    Root.Level = 1;
    // Declared so: a pointer operand (STOP 1).
    Itself.Declared.push_back(Root);
    Left.push_back(Itself);
    CIntegerAlternatives Right;
    operandTerms(Value, Right, 0, /*Narrowed=*/false);
    CIntegerAlternatives Both;
    combineTerms(Left, Right, Both);
    alternativeRoots(Value, Both, Roots, 0);
  } else
    argumentRoots(Value, Type, Roots);
  if (isIntegerType(Type)) {
    Site.IntegerTarget = true;
    judge(Site, Roots, AllLevels);
    return;
  }
  judge(Site, Roots, constLevels(Type, false, Context));
}

void CCastAwayConstAnalysis::judgeBitCast(const Expr *SiteExpr,
                                          const Expr *Source, QualType Target) {
  CSite Site;
  Site.Kind = ESite::BitCast;
  Site.E = SiteExpr;
  Site.Loc = reportAt(SiteExpr->getBeginLoc(), &Site.Note);
  Site.Operand = Source;
  Site.Consumable = true;
  const QualType From = Source->getType();
  // Position by position (the one type comparison, after the third audit):
  // each pointer of the target, and what the source holds there.
  llvm::SmallVector<CPositionChange, 4> Changes;
  llvm::SmallVector<const FieldDecl *, 2> Filled;
  if (!comparePositions(From, Target, Context, Changes, &Filled)) {
    // Positions that can't be told: whatever the target reads as a pointer
    // is unknown.
    if (holdsPointer(Target, Context)) {
      CRoot Root;
      Root.E = Source;
      Root.Level = 1;
      Root.CutOff = true;
      Site.Kind = ESite::IntegerToPointer;
      judge(Site, {Root}, levelBit(1));
    }
    return;
  }
  // The whole source is one scalar: its roots are its own.
  QualType Shape = From;
  const castaway::EType FromKind = shapeOf(Shape, Context).Kind;
  const bool Whole = FromKind != castaway::EType::Record &&
                     FromKind != castaway::EType::Array;
  bool Listed = judgeFilledMembers(Site, Filled, "bit-cast");
  for (const CPositionChange &Change : Changes) {
    switch (Change.Kind) {
    case EPositionChange::IntegerToPointer:
    case EPositionChange::UnknownToPointer: {
      // A pointer from what isn't one: site 3.
      CSite Integer = Site;
      Integer.Kind = ESite::IntegerToPointer;
      const CLevels Levels = nonConstLevels(Change.To, false, Context);
      if (!Levels) {
        list(SiteExpr, Site.Loc, Source, "integer-to-pointer", "not-a-site",
             "points-to-const");
        Listed = true;
        continue;
      }
      CRoots Roots;
      if (Change.Kind == EPositionChange::IntegerToPointer && Whole)
        integerRoots(Source, Roots);
      else if (Change.Kind == EPositionChange::IntegerToPointer) {
        // An integer inside the source's bytes: what it holds can't be told.
        CRoot Root;
        Root.Kind = ERoot::Integer;
        Root.E = Source;
        Root.Level = 1;
        Root.AtRoot = true;
        Roots.push_back(Root);
      } else {
        // The bytes of something else: unknown.
        CRoot Root;
        Root.E = Source;
        Root.Level = 1;
        Root.CutOff = true;
        Roots.push_back(Root);
      }
      judge(Integer, Roots, Levels);
      Listed = true;
      continue;
    }
    case EPositionChange::Pointer: {
      if (!Change.Change.Const && !Change.Change.UnsafeAddLevels)
        continue;
      if (Change.Change.Const) {
        CRoots Roots;
        // The whole source is the pointer read: through what it is made from
        // (a glvalue is loaded).
        if (Whole && Source->isGLValue())
          loadedRoots(Source, Roots);
        else if (Whole)
          pointerRoots(Source, Roots);
        else {
          // A pointer held in a record or an array: the pointer member
          // isn't followed (the bytes of a whole object); its object is
          // what the source type says.
          CRoot Root;
          Root.Kind = ERoot::Other;
          Root.E = Source;
          Root.Level = 1;
          Roots.push_back(Root);
        }
        judge(Site, Roots, Whole ? Change.Change.Const : levelBit(1));
      }
      // Const added below a level without it (decision 7), which a bit cast
      // can do as a cast can (after the second audit), also inside a record
      // or an array (after the third audit).
      if (Change.Change.UnsafeAddLevels)
        judgeUnsafeAdd(Site, Change.Change.UnsafeAddLevels, "bit-cast");
      Listed = true;
      continue;
    }
    }
  }
  if (!Listed && isPointerLike(Target, Context))
    list(SiteExpr, Site.Loc, Source, "bit-cast", "not-a-site",
         "no-const-taken");
}

bool CCastAwayConstAnalysis::judgeFilledMembers(
    const CSite &Site, llvm::ArrayRef<const FieldDecl *> Filled,
    StringRef Kind) {
  // A member declared so filled from other bytes: a store into it that
  // isn't judged (decision 9: what is stored in it must be judged).
  bool Judged = false;
  for (const FieldDecl *Field : Filled) {
    if (!declaredSlot(Field))
      continue;
    Judged = true;
    Check->report(Site.Loc, declaredViewText(Field), SM, Site.Note);
    list(Site.E, Site.Loc, Site.Operand, Kind, "reported",
         "reported:declared-member");
  }
  return Judged;
}

bool CCastAwayConstAnalysis::holdsDeclaredMember(QualType T,
                                                 unsigned Depth) const {
  if (T.isNull() || Depth > 16)
    return false;
  // By the type table: through wrappers and arrays to a record.
  for (int Step = 0; !T.isNull() && Step < 64; ++Step) {
    const castaway::CTypeNode Node = shapeOf(T, Context);
    if (Node.Kind != castaway::EType::Array)
      break;
    T = castaway::arrayElement(T);
  }
  if (T.isNull() ||
      castaway::classifyType(T.getTypePtr()).Kind != castaway::EType::Record)
    return false;
  const auto *Record = T->getAsRecordDecl();
  if (!Record)
    return false;
  if (const auto *Class = dyn_cast<CXXRecordDecl>(Record);
      Class && Class->hasDefinition())
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (holdsDeclaredMember(Base.getType(), Depth + 1))
        return true;
  for (const FieldDecl *Field : Record->fields())
    if (declaredSlot(Field) || holdsDeclaredMember(Field->getType(), Depth + 1))
      return true;
  return false;
}

const Expr *CCastAwayConstAnalysis::beforeConversions(const Expr *E) const {
  // Past wrappers and the implicit conversions that keep the pointer (to
  // `void *`), but not past a load or an array's decay (after the third
  // audit: an array operand is the pointer its decay gives).
  for (int Depth = 0; E && Depth < 64; ++Depth) {
    const castaway::CNode Node = castaway::classify(E, Context);
    if (Node.Kind == castaway::EKind::Paren ||
        (Node.Kind == castaway::EKind::Cast && !Node.Explicit &&
         Node.Conversion == castaway::EConversion::KeepObject)) {
      E = Node.Operand;
      continue;
    }
    return E;
  }
  return E;
}

void CCastAwayConstAnalysis::judgeMemoryCopy(const Expr *Call,
                                             const Expr *DestinationArgument,
                                             const Expr *SourceArgument) {
  const Expr *Destination = beforeConversions(DestinationArgument);
  const Expr *Source = beforeConversions(SourceArgument);
  const QualType To = nextLevel(Destination->getType(), Context);
  const QualType From = nextLevel(Source->getType(), Context);
  if (To.isNull() || From.isNull() || To->isVoidType() || From->isVoidType() ||
      To->isCharType() || From->isCharType())
    return;
  if (!holdsPointerToConst(From, Context) && !holdsDeclaredMember(To))
    return;
  CSite Site;
  Site.Kind = ESite::MemoryCopy;
  Site.E = Call;
  Site.Loc = reportAt(Call->getBeginLoc(), &Site.Note);
  Site.Operand = Source;
  // What is copied, position by position (the one type comparison): a
  // pointer to const copied into a pointer to non-const.
  llvm::SmallVector<CPositionChange, 4> Changes;
  llvm::SmallVector<const FieldDecl *, 2> Filled;
  if (!comparePositions(From, To, Context, Changes, &Filled)) {
    list(Call, Site.Loc, Source, "memcpy", "not-a-site", "same-type-or-bytes");
    return;
  }
  bool Judged = judgeFilledMembers(Site, Filled, "memcpy");
  for (const CPositionChange &Change : Changes) {
    // An integer's or anything else's bytes copied into a pointer: the
    // stated limit of representation punning.
    if (Change.Kind != EPositionChange::Pointer || !Change.Change.Const)
      continue;
    Judged = true;
    CRoots Roots;
    if (isPointerLike(From, Context) && isPointerLike(To, Context)) {
      // The pointer copied is what the source points to: loaded.
      CRoots Objects;
      pointerRoots(SourceArgument, Objects);
      for (CRoot Root : Objects) {
        if (Root.Kind == ERoot::StringLiteral ||
            Root.Kind == ERoot::ConstTemporary)
          Root.Kind = ERoot::Other;
        Root.ConstObject = false;
        ++Root.Level;
        Root.ObjectType = nextLevel(From, Context);
        Roots.push_back(Root);
      }
      judge(Site, Roots, Change.Change.Const);
    } else {
      CRoot Root;
      Root.Kind = ERoot::Other;
      Root.E = Source;
      Root.Level = 1;
      Roots.push_back(Root);
      judge(Site, Roots, levelBit(1));
    }
  }
  if (!Judged)
    list(Call, Site.Loc, Source, "memcpy", "not-a-site",
         isPointerLike(From, Context) && isPointerLike(To, Context) ? "no-const-taken"
                                                  : "same-type-or-bytes");
}

/// Whether \p Callee is one of the builtins of C variable arguments
/// themselves (`va_start`, `va_end`, `va_copy` in every spelling; `va_arg` is
/// no call): what they are given is the list and the last named parameter,
/// never an argument a variadic callee reads back.
static bool vaListBuiltin(const FunctionDecl *Callee) {
  if (!Callee)
    return false;
  switch (Callee->getBuiltinID()) {
  case Builtin::BI__builtin_va_start:
  case Builtin::BI__builtin_c23_va_start:
  case Builtin::BI__builtin_stdarg_start:
  case Builtin::BI__va_start:
  case Builtin::BIva_start:
  case Builtin::BIva_end:
  case Builtin::BI__builtin_va_end:
  case Builtin::BIva_copy:
  case Builtin::BI__builtin_va_copy:
  case Builtin::BI__builtin_ms_va_start:
  case Builtin::BI__builtin_ms_va_end:
  case Builtin::BI__builtin_ms_va_copy:
  case Builtin::BI__builtin_zos_va_start:
  case Builtin::BI__builtin_zos_va_end:
  case Builtin::BI__builtin_zos_va_copy:
    return true;
  default:
    return false;
  }
}

void CCastAwayConstAnalysis::initialize(const CDestination &Into,
                                        const Expr *Value,
                                        const Stmt *Anchor) {
  if (!Value)
    return;
  switch (Into.Kind) {
  case CDestination::EKind::Declaration: {
    // A store into a pointer, reference or integer declared so (2.3.4); a
    // compound assignment of a pointer steps what it holds itself.
    const ValueDecl *Stored = Into.Declared;
    if (!Stored || !credited(Stored) || Stored->getType()->isDependentType())
      return;
    // A default member initializer is judged where it is written.
    if (castaway::classify(Value, Context).Kind ==
        castaway::EKind::DefaultInitializer)
      return;
    if (Into.Compound && !isIntegerType(Stored->getType())) {
      if (!inPattern())
        list(cast<Expr>(Anchor), cast<BinaryOperator>(Anchor)->getOperatorLoc(),
             cast<BinaryOperator>(Anchor)->getLHS(), "store", "justified",
             "compound-assignment-of-itself");
      return;
    }
    judgeStore(Stored, Value, Value->getBeginLoc(), cast<Expr>(Anchor),
               Into.Compound, Into.Assigned);
    return;
  }
  case CDestination::EKind::Parameter: {
    const FunctionDecl *Callee = Into.Callee;
    // An explicit specialization by its own declaration (namesAnnotated).
    if (Callee &&
        Callee->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
      Callee = Callee->getMostRecentDecl();
    if (Callee && Into.Index < Callee->getNumParams()) {
      if (castsAwayParameter(Callee, Into.Index)) {
        judgeArgument(Value, Callee->getParamDecl(Into.Index), Callee,
                      Into.Call);
        return;
      }
      // A cast helper (2.2 item 2): the call is the site, its result may be
      // consumed.
      if (const std::optional<unsigned> Helper = castHelperParameter(Callee);
          Helper && *Helper == Into.Index) {
        CSite Site;
        Site.Kind = ESite::CastHelper;
        Site.E = Into.Call;
        Site.Loc = reportAt(Into.Call->getBeginLoc(), &Site.Note);
        Site.Operand = Value;
        Site.Consumable = true;
        const QualType Parameter = Callee->getParamDecl(Into.Index)->getType();
        Site.Glvalue = Parameter->isReferenceType();
        CRoots Roots;
        if (Site.Glvalue)
          objectRoots(Value, Roots);
        else
          pointerRoots(Value, Roots);
        judge(Site, Roots,
              levelChange(Parameter, Callee->getReturnType(), Site.Glvalue,
                          Context)
                  .Const);
      }
      return;
    }
    // Site 6: what holds a pointer to const given to C `...` without a
    // format attribute, of any callee whose type is variadic; never of the
    // variable arguments' own builtins (`va_start`'s last named parameter is
    // no argument read back: vaListBuiltin).
    if (!Into.Variadic || Into.Formatted ||
        !holdsPointerToConst(Value->getType(), Context) ||
        vaListBuiltin(Callee))
      return;
    if (Callee && listedReadOnlyParameter(Callee, Into.Index))
      return;
    // A call through a field holding the function's pointer: the field's
    // qualified name in ReadOnlyDeclarations (`CLib::m_fLookup[:i]`).
    const FieldDecl *Field = Callee ? nullptr : calledField(Into.Call);
    if (Field && listedReadOnlyFieldParameter(Field, Into.Index))
      return;
    CSite Site;
    Site.Kind = ESite::VariableArguments;
    Site.CalleeField = Field;
    Site.E = Value;
    Site.Loc = reportAt(Value->getBeginLoc(), &Site.Note);
    Site.Operand = Value;
    Site.Callee = Callee;
    CRoots Roots;
    if (isPointerLike(Value->getType(), Context))
      pointerRoots(Value, Roots);
    else {
      CRoot Root;
      Root.Kind = ERoot::Other;
      Root.E = Value;
      Root.Level = 1;
      Roots.push_back(Root);
    }
    judge(Site, Roots,
          isPointerLike(Value->getType(), Context)
              ? constLevels(Value->getType(), false, Context)
              : levelBit(1));
    return;
  }
  case CDestination::EKind::Object: {
    // The object of a const member function declared so (2.3.1).
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Into.Callee);
    if (!Method || !Method->isInstance() || !Method->isConst() ||
        Method->isExplicitObjectMemberFunction() || !credited(Method))
      return;
    CSite Site;
    Site.Kind = ESite::Object;
    Site.E = Value;
    Site.Loc = reportAt(Value->getBeginLoc().isValid() ? Value->getBeginLoc()
                                                       : Into.Call->getBeginLoc(),
                        &Site.Note);
    if (Site.Loc.isInvalid())
      Site.Loc = reportAt(Into.Call->getBeginLoc(), &Site.Note);
    Site.Operand = Value;
    Site.Callee = Method;
    CRoots Roots;
    if (Into.Arrow)
      pointerRoots(Value, Roots);
    else
      objectRoots(Value, Roots);
    judge(Site, Roots, levelBit(1));
    return;
  }
  case CDestination::EKind::Anonymous:
    // What no declaration names isn't declared so.
    return;
  }
}

/// Whether \p Call can be a site at all, told from its declarations alone
/// (the check's cost: the effects of a call are asked only then).
bool CCastAwayConstAnalysis::callMayBeSite(const CallExpr *Call,
                                           const CCallBinding &Binding) {
  // Of any callee whose type is variadic (after the third audit).
  for (const auto &[Value, Index] : Binding.Arguments)
    if (Binding.variadic(Index) &&
        holdsPointerToConst(Value->getType(), Context))
      return true;
  const FunctionDecl *Callee = Binding.Callee;
  if (!Callee)
    return false;
  for (unsigned Index = 0; Index < Callee->getNumParams(); ++Index)
    if (castsAwayParameter(Callee, Index))
      return true;
  if (castHelperParameter(Callee))
    return true;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      Method && Method->isInstance() && Method->isConst() &&
      mayBeAnnotated(Method) && credited(Method))
    return true;
  if (listedFunction(Callee, Facts.MemoryCopyFunctions) ||
      listedFunction(Callee, Facts.BitCastFunctions))
    return true;
  unsigned First = 0;
  if (const FunctionDecl *Target = actorCallTarget(Call, First))
    for (unsigned Index = 0; Index < Target->getNumParams(); ++Index)
      if (castsAwayParameter(Target, Index))
        return true;
  return false;
}

/// The function type a call's callee has: of a function, through a pointer
/// or a reference to one, or of a member function.
static const FunctionProtoType *calleePrototype(const Expr *Callee,
                                                const ASTContext &Context) {
  if (!Callee)
    return nullptr;
  // Called through `.*` or `->*`: the member pointer's type (after the fifth
  // audit; the bound member itself has no type of its own).
  for (int Depth = 0; Callee && Depth < 16; ++Depth) {
    const castaway::CNode Node = castaway::classify(Callee, Context);
    if (Node.Kind == castaway::EKind::Paren) {
      Callee = Node.Operand;
      continue;
    }
    if (Node.Kind == castaway::EKind::PointerToMember)
      Callee = Node.Second;
    break;
  }
  if (!Callee)
    return nullptr;
  QualType Type = Callee->getType();
  if (Type.isNull())
    return nullptr;
  // Through a level of any kind (the type table) to the function.
  if (const QualType Pointee = nextLevel(Type, Context); !Pointee.isNull())
    Type = Pointee;
  if (Type->isSpecificPlaceholderType(BuiltinType::BoundMember))
    return nullptr;
  return Type->getAs<FunctionProtoType>();
}

void CCastAwayConstAnalysis::judgeCall(const Expr *E,
                                       const castaway::CNode &Node) {
  if (E->isInstantiationDependent() || inSystemHeader(E->getBeginLoc()))
    return;
  switch (Node.Kind) {
  case castaway::EKind::FunctionCall: {
    const auto *Call = cast<CallExpr>(E);
    // Each argument given to its parameter, and the object to `this`, bound
    // from the call node and the callee's type (bindCall: every kind of
    // call, a function, a member, a static member, an operator, a call
    // operator, a lambda, through a pointer, the coroutine promise's).
    const CCallBinding Binding = bindCall(Call, Context);
    const FunctionDecl *Callee = Binding.Callee;
    if (!callMayBeSite(Call, Binding) || inPattern() || Unevaluated)
      return;
    const bool Formatted = Callee && Callee->hasAttr<FormatAttr>();
    if (Binding.Object) {
      CDestination Into;
      Into.Call = Call;
      Into.Kind = CDestination::EKind::Object;
      Into.Callee = Callee;
      Into.Arrow = Binding.Arrow;
      initialize(Into, Binding.Object, Call);
    }
    for (const auto &[Value, Index] : Binding.Arguments) {
      CDestination Into;
      Into.Call = Call;
      Into.Kind = CDestination::EKind::Parameter;
      // The declarations of the function called directly; through a
      // pointer only its type is known.
      Into.Callee = Callee;
      Into.Index = Index;
      Into.Variadic = Binding.variadic(Index);
      Into.Formatted = Formatted;
      initialize(Into, Value, Call);
    }
    if (!Callee)
      return;
    // An actor call binds its arguments to the target's parameters
    // (§2.0.4).
    unsigned First = 0;
    if (const FunctionDecl *Target = actorCallTarget(Call, First))
      for (unsigned Index = 0; Index < Target->getNumParams() &&
                               First + Index < Call->getNumArgs();
           ++Index)
        if (castsAwayParameter(Target, Index))
          judgeArgument(Call->getArg(First + Index), Target->getParamDecl(Index),
                        Target, Call);
    // Site 5: a typed copy of the bytes of a pointer to const.
    if (listedFunction(Callee, Facts.MemoryCopyFunctions) &&
        Call->getNumArgs() >= 2)
      judgeMemoryCopy(Call, Call->getArg(0), Call->getArg(1));
    // Site 4: a bit cast by a function.
    if (listedFunction(Callee, Facts.BitCastFunctions) &&
        Call->getNumArgs() == 1)
      judgeBitCast(Call, Call->getArg(0), Call->getType());
    return;
  }
  case castaway::EKind::Construction: {
    const CCallBinding Binding = bindCall(E, Context);
    const FunctionDecl *Constructor = Binding.Callee;
    if (!Constructor)
      return;
    bool Site = false;
    for (unsigned Index = 0; !Site && Index < Constructor->getNumParams();
         ++Index)
      Site = castsAwayParameter(Constructor, Index);
    for (const auto &[Value, Index] : Binding.Arguments)
      Site = Site || (Binding.variadic(Index) &&
                      holdsPointerToConst(Value->getType(), Context));
    if (!Site || inPattern() || Unevaluated)
      return;
    // Each argument given to its parameter (also of a constructor that is
    // inherited, by the one that runs), the variadic tail too.
    for (const auto &[Value, Index] : Binding.Arguments) {
      CDestination Into;
      Into.Kind = CDestination::EKind::Parameter;
      Into.Callee = Constructor;
      Into.Index = Index;
      Into.Call = E;
      Into.Variadic = Binding.variadic(Index);
      Into.Formatted = Constructor->hasAttr<FormatAttr>();
      initialize(Into, Value, E);
    }
    return;
  }
  case castaway::EKind::ObjCMessage: {
    // The arguments of a message given to the method's parameters: an
    // Objective-C method carries no annotation the check credits; its C
    // variable arguments are site 6.
    const auto *Message = cast<ObjCMessageExpr>(E);
    const ObjCMethodDecl *Method = Message->getMethodDecl();
    if (!Method || !Method->isVariadic() || inPattern() || Unevaluated)
      return;
    for (unsigned Index = Method->param_size(); Index < Message->getNumArgs();
         ++Index) {
      CDestination Into;
      Into.Kind = CDestination::EKind::Parameter;
      Into.Index = Index;
      Into.Call = Message;
      Into.Variadic = true;
      Into.Formatted = Method->hasAttr<FormatAttr>();
      initialize(Into, Message->getArg(Index), Message);
    }
    return;
  }
  // The constructor a derived class inherits runs with the parameters of the
  // one it is in, judged where that one is called; Objective-C literals are
  // given objects, which hold no pointer to const.
  case castaway::EKind::InheritedConstruction:
  case castaway::EKind::ObjCLiteral:
    return;
  CASES_WRAPPER:
  case castaway::EKind::StatementExpression:
  case castaway::EKind::Cast:
  CASES_INITIALIZATION_NO_VALUE:
  case castaway::EKind::Temporary:
  case castaway::EKind::CompoundLiteral:
  case castaway::EKind::Name:
  case castaway::EKind::Member:
  case castaway::EKind::This:
  case castaway::EKind::String:
  case castaway::EKind::Null:
  CASES_OTHER_LEAF:
  case castaway::EKind::Dereference:
  case castaway::EKind::AddressOf:
  case castaway::EKind::Subscript:
  case castaway::EKind::Additive:
  case castaway::EKind::Comma:
  case castaway::EKind::Conditional:
  CASES_ARITHMETIC:
  CASES_REST:
    return;
  }
}

void CCastAwayConstAnalysis::judgeInitialization(const Stmt *S,
                                                 const castaway::CNode &Node) {
  if (inSystemHeader(S->getBeginLoc()))
    return;
  switch (Node.Kind) {
  case castaway::EKind::InitList:
  case castaway::EKind::ParenListInit: {
    // Each member of an aggregate given its element (braces, parentheses,
    // designated, nested: each form's semantic one), when the record has a
    // member with an annotation.
    QualType Type = cast<Expr>(S)->getType();
    if (shapeOf(Type, Context).Kind != castaway::EType::Record)
      return;
    const RecordDecl *Record = Type->getAsRecordDecl();
    if (!Record ||
        !llvm::any_of(Record->fields(),
                      [](const FieldDecl *Field) {
                        return Field->hasAttrs() &&
                               Field->hasAttr<AnnotateAttr>();
                      }) ||
        cast<Expr>(S)->isInstantiationDependent())
      return;
    llvm::SmallVector<std::pair<const Expr *, const FieldDecl *>, 8> Members;
    aggregateMembers(cast<Expr>(S), Node, Context, Members);
    for (const auto &[Value, Field] : Members) {
      CDestination Into;
      Into.Kind = CDestination::EKind::Declaration;
      Into.Declared = Field;
      initialize(Into, Value, Value);
    }
    return;
  }
  case castaway::EKind::Assignment:
  case castaway::EKind::CompoundAssignment: {
    // What an assignment designates directly: a declaration declared so.
    if (cast<Expr>(S)->isInstantiationDependent())
      return;
    llvm::SmallVector<const ValueDecl *, 2> Decls;
    destinationDecls(Node.Operand, Decls);
    for (const ValueDecl *Stored : Decls) {
      if (!(isa<VarDecl>(Stored) || isa<FieldDecl>(Stored)) ||
          !Stored->hasAttrs() || !Stored->getMostRecentDecl())
        continue;
      CDestination Into;
      Into.Kind = CDestination::EKind::Declaration;
      Into.Declared = Stored;
      Into.Assigned = true;
      Into.Compound = Node.Kind == castaway::EKind::CompoundAssignment;
      // An assignment judges what it stores; its anchor is itself.
      initialize(Into, Node.Second, S);
    }
    // A variable whose annotation is on its first declaration.
    for (const ValueDecl *Stored : Decls)
      if (const auto *Variable = dyn_cast<VarDecl>(Stored);
          Variable && !Variable->hasAttrs() &&
          Variable->getFirstDecl()->hasAttr<AnnotateAttr>()) {
        CDestination Into;
        Into.Kind = CDestination::EKind::Declaration;
        Into.Declared = Variable;
        Into.Assigned = true;
      Into.Compound = Node.Kind == castaway::EKind::CompoundAssignment;
        initialize(Into, Node.Second, S);
      }
    return;
  }
  case castaway::EKind::Return: {
    // Each return of an integer result declared so (2.3.4), in its own body
    // (a lambda's is its own). A const member function declared so is about
    // its object (Fn), never its result: the two forms are written in the
    // same place.
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Body);
    if (!Node.Operand || !Function || !isIntegerType(Function->getReturnType()) ||
        Node.Operand->isInstantiationDependent())
      return;
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Method && Method->isInstance() && Method->isConst())
      return;
    if (!credited(Function))
      return;
    judgeStore(Function, Node.Operand, Node.Operand->getBeginLoc(),
               Node.Operand);
    return;
  }
  case castaway::EKind::New: {
    // The placement arguments given to the allocation function's
    // parameters; what is made is given its value by its own initializer.
    const auto *New = cast<CXXNewExpr>(S);
    const FunctionDecl *Allocator = New->getOperatorNew();
    if (!Allocator || !mayBeAnnotated(Allocator) || inPattern() ||
        Unevaluated || New->isInstantiationDependent())
      return;
    // Bound by the one binding of a call (bindCall).
    for (const auto &[Value, Index] : bindCall(New, Context).Arguments) {
      CDestination Into;
      Into.Kind = CDestination::EKind::Parameter;
      Into.Callee = Allocator;
      Into.Index = Index;
      Into.Call = New;
      initialize(Into, Value, S);
    }
    return;
  }
  // A variable's initializer is judged at the variable (also one outside a
  // statement); what the others initialize no declaration names: an element,
  // a temporary, what is thrown, a capture.
  case castaway::EKind::DeclarationStatement:
  case castaway::EKind::ArrayInitLoop:
  case castaway::EKind::Coreturn:
  case castaway::EKind::Throw:
  case castaway::EKind::InitializerList:
  case castaway::EKind::DesignatedUpdate:
  case castaway::EKind::CompoundLiteral:
  case castaway::EKind::Temporary:
    return;
  CASES_WRAPPER:
  case castaway::EKind::StatementExpression:
  case castaway::EKind::Cast:
  CASES_CALL:
  case castaway::EKind::Name:
  case castaway::EKind::Member:
  case castaway::EKind::This:
  case castaway::EKind::String:
  case castaway::EKind::Null:
  CASES_OTHER_LEAF:
  case castaway::EKind::Dereference:
  case castaway::EKind::AddressOf:
  case castaway::EKind::Subscript:
  case castaway::EKind::Additive:
  case castaway::EKind::Comma:
  case castaway::EKind::Conditional:
  CASES_ARITHMETIC:
  CASES_REST:
    return;
  }
}

void CCastAwayConstAnalysis::judgeLeaf(const Expr *E,
                                       const castaway::CNode &Node) {
  if (Node.Kind != castaway::EKind::Name && Node.Kind != castaway::EKind::Member)
    return;
  const ValueDecl *Declared = Node.Declared;
  if (!Declared)
    return;
  // The converted template arguments of a specialization it names.
  if ((!Node.Arguments.empty() || isa<FunctionDecl>(Declared) ||
       isa<VarTemplateSpecializationDecl>(Declared)) &&
      !E->isInstantiationDependent() && !Unevaluated &&
      !inSystemHeader(E->getBeginLoc()) && (!inPattern() || ParameterDefault)) {
    const TemplateArgumentList *Converted = nullptr;
    const TemplateParameterList *Parameters = nullptr;
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared)) {
      if (Function->getPrimaryTemplate()) {
        Converted = Function->getTemplateSpecializationArgs();
        Parameters = Function->getPrimaryTemplate()->getTemplateParameters();
      }
    } else if (const auto *Variable =
                   dyn_cast<VarTemplateSpecializationDecl>(Declared)) {
      Converted = &Variable->getTemplateArgs();
      Parameters = Variable->getSpecializedTemplate()->getTemplateParameters();
    }
    if (Converted) {
      // The binder forms of an actor call: the function named is called.
      const FunctionDecl *Called = nullptr;
      if (const Stmt *Parent = parentOf(Ancestors.size() - 1);
          Parent && Ancestors[Ancestors.size() - 2].Node.Kind ==
                        castaway::EKind::FunctionCall) {
        unsigned First = 0;
        Called = actorCallTarget(cast<CallExpr>(Parent), First);
      }
      judgeConvertedArguments(Converted->asArray(), Node.Arguments, Parameters,
                              E->getBeginLoc(), Called);
    }
  }
  // A view of a pointer or integer declared so (decision 9), also `&C::m`.
  if ((isa<VarDecl>(Declared) || isa<FieldDecl>(Declared)) &&
      Declared->hasAttrs() && Declared->hasAttr<AnnotateAttr>())
    judgeDeclaredView(E, Declared);
  // A function with a parameter, or that is a const member function,
  // declared so, named other than to call it.
  if (const auto *Function = dyn_cast<FunctionDecl>(Declared);
      Function && Node.Kind == castaway::EKind::Name &&
      mayBeAnnotated(Function))
    judgeFunctionReference(E, Function);
}

/// Whether the walk's top entry is the value of a non-type template
/// parameter in an instantiation (through `&`, parentheses and
/// conversions): a use of the parameter, formed where the template argument
/// is written, which is judged there.
bool CCastAwayConstAnalysis::templateParameterUse() const {
  for (size_t Index = Ancestors.size() - 1; Index > 0 && Index + 8 > Ancestors.size();
       --Index) {
    if (!parentOf(Index))
      return false;
    const castaway::CNode &Parent = Ancestors[Index - 1].Node;
    if (Parent.Kind == castaway::EKind::SubstitutedParameter)
      return true;
    if (!(Parent.Kind == castaway::EKind::Paren ||
          (Parent.Kind == castaway::EKind::Cast && !Parent.Explicit) ||
          Parent.Kind == castaway::EKind::AddressOf))
      return false;
  }
  return false;
}

void CCastAwayConstAnalysis::judgeDeclaredView(const Expr *Ref,
                                               const ValueDecl *Declared) {
  // A const declaration can't be stored into through a view of it; a cast
  // that takes its const away is reported as a const object's.
  if (Ref->isInstantiationDependent() || inSystemHeader(Ref->getBeginLoc()) ||
      !declaredSlot(Declared) || Declared->getType().isConstQualified())
    return;
  static constexpr StringRef Kind = "declared-view";
  SourceLocation Note;
  const SourceLocation Loc = reportAt(Ref->getBeginLoc(), &Note);
  // A template parameter's default argument is judged where written, also
  // in a template (after the second audit).
  if (StringRef Reason = "template-pattern";
      !ParameterDefault && inPattern(&Reason)) {
    list(Ref, Loc, Ref, Kind, "not-judged", Reason);
    return;
  }
  if (Unevaluated) {
    list(Ref, Loc, Ref, Kind, "not-judged", "unevaluated");
    return;
  }
  // The use of a template parameter whose argument names it: the view is
  // formed where the argument is written, and judged there.
  if (templateParameterUse()) {
    list(Ref, Loc, Ref, Kind, "not-a-site", "template-parameter-use");
    return;
  }
  // Named as const (a member of a const object, a const structured
  // binding): no view without const is formed.
  if (isConst(Ref->getType(), Context)) {
    list(Ref, Loc, Ref, Kind, "not-a-site", "const-view");
    return;
  }
  // The destination of a direct store (judged as a store, 2.3.4), or a step
  // of what it holds itself, through parentheses, a conditional's arm and a
  // comma's right side (after the first audit).
  for (size_t Index = Ancestors.size() - 1; Index > 0; --Index) {
    const Stmt *Current = Ancestors[Index].S;
    if (!parentOf(Index))
      break;
    const castaway::CNode &Parent = Ancestors[Index - 1].Node;
    if (Parent.Kind == castaway::EKind::Paren)
      continue;
    if (Parent.Kind == castaway::EKind::Conditional &&
        (Parent.Operand == Current || Parent.Second == Current) &&
        cast<Expr>(Ancestors[Index - 1].S)->isGLValue())
      continue;
    if (Parent.Kind == castaway::EKind::Comma && Parent.Second == Current)
      continue;
    if ((Parent.Kind == castaway::EKind::Assignment ||
         Parent.Kind == castaway::EKind::CompoundAssignment) &&
        Parent.Operand == Current) {
      list(Ref, Loc, Ref, Kind, "not-a-site",
           Parent.Kind == castaway::EKind::Assignment ? "direct-store"
                                                      : "direct-step");
      return;
    }
    if (Parent.Kind == castaway::EKind::Increment) {
      list(Ref, Loc, Ref, Kind, "not-a-site", "direct-step");
      return;
    }
    // A lambda's capture of it by reference: in the lambda it is named
    // itself, so its stores there are direct and judged, and a view formed
    // there is judged there.
    if (Parent.Kind == castaway::EKind::Lambda) {
      list(Ref, Loc, Ref, Kind, "not-a-site", "captured-by-reference");
      return;
    }
    break;
  }
  const CUse Use = useOf(levelBit(1), /*Glvalue=*/true);
  if (Use.Kind != EUse::Kept) {
    list(Ref, Loc, Ref, Kind, "consumed", useName(Use.Kind));
    return;
  }
  Check->report(Loc, declaredViewText(Declared), SM, Note);
  list(Ref, Loc, Ref, Kind, "reported", "reported:declared-view");
}

void CCastAwayConstAnalysis::judgeUnion(const RecordDecl *Union) {
  if (Union->isDependentContext() || inSystemHeader(Union->getLocation()))
    return;
  for (const FieldDecl *Member : Union->fields()) {
    const QualType Type = Member->getType();
    if (!holdsPointerToConst(Type, Context))
      continue;
    for (const FieldDecl *Other : Union->fields()) {
      if (Other == Member)
        continue;
      // The same type with more const at every level is fine (the one type
      // comparison: no level loses const).
      const QualType Them = Other->getType();
      if (stripAllQualifiers(Them, Context) ==
              stripAllQualifiers(Type, Context) &&
          !levelChange(Type, Them, /*Glvalue=*/false, Context).Const)
        continue;
      Check->report(reportAt(Member->getLocation()),
                   name(Member) +
                       " holds a pointer to const in a union with " +
                       name(Other) +
                       ", through which it is read back without const; take "
                       "the union apart, or give both members the same const",
                   SM);
      break;
    }
  }
}

/// Whether the walk's top entry, naming \p Function, is only the callee of a
/// direct call, also with operator syntax, `(*f)(...)` and `(&f)(...)`, or
/// the target of an actor call that actorCallTarget recognises:
/// `Actor(&C::f, ...)`, `Actor.f_Call(&C::f, ...)`, and the binder forms
/// `Actor.f_Bind<&C::f>(...)` and f_BindByValue, the function given as the
/// member call's template argument (after the second audit).
bool CCastAwayConstAnalysis::namedOnlyForCall(const FunctionDecl *Function) {
  // Past a template argument only the binder forms' member call counts.
  bool ThroughArgument = false;
  size_t Index = Ancestors.size() - 1;
  while (Index > 0) {
    const Stmt *Current = Ancestors[Index].S;
    const CAncestor &Above = Ancestors[Index - 1];
    if (Above.Boundary == EBoundary::TemplateArgument) {
      // On from the name whose template argument it is: a member (the
      // binder's member call); a function template given it names it.
      size_t Owner = Index - 1;
      while (Owner > 0 && Ancestors[Owner].S != Above.Owner)
        --Owner;
      if (!Above.Owner || Ancestors[Owner].S != Above.Owner ||
          Ancestors[Owner].Node.Kind != castaway::EKind::Member)
        return false;
      ThroughArgument = true;
      Index = Owner;
      continue;
    }
    if (Above.Boundary != EBoundary::None || !Above.S)
      return false;
    switch (Above.Node.Kind) {
    case castaway::EKind::FunctionCall: {
      const auto *Call = cast<CallExpr>(Above.S);
      if (!ThroughArgument && Call->getCallee() == Current)
        return true;
      unsigned First = 0;
      const FunctionDecl *Target = actorCallTarget(Call, First);
      return Target &&
             Target->getCanonicalDecl() == Function->getCanonicalDecl();
    }
    // Past what keeps naming it: decay, parentheses, `&`, `*`, a member
    // the call is made through, materialized for a forwarding reference of
    // an actor call.
    case castaway::EKind::Paren:
    case castaway::EKind::Cast:
    case castaway::EKind::AddressOf:
    case castaway::EKind::Dereference:
    case castaway::EKind::Member:
    case castaway::EKind::SubstitutedParameter:
    case castaway::EKind::Temporary:
    case castaway::EKind::BindTemporary:
      --Index;
      continue;
    default:
      return false;
    }
  }
  return false;
}

bool CCastAwayConstAnalysis::namesAnnotated(const FunctionDecl *Function) const {
  if (!Function)
    return false;
  // An explicit specialization by its own declaration, not the one clang
  // made for it at the template's place (which a converted template argument
  // or a call through a template parameter names).
  Function = Function->getMostRecentDecl();
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      Method && Method->isInstance() && Method->isConst() && credited(Method))
    return true;
  for (unsigned Index = 0; Index < Function->getNumParams(); ++Index)
    if (credited(Function->getParamDecl(Index)))
      return true;
  return false;
}

void CCastAwayConstAnalysis::reportNaming(const FunctionDecl *Function,
                                          SourceLocation Loc) {
  Check->report(reportAt(Loc),
               "a pointer to " + name(Function) +
                   ", which takes the const away from what it is given, can "
                   "call it with what isn't verified to allow it; call it "
                   "directly",
               SM);
}

void CCastAwayConstAnalysis::judgeFunctionReference(
    const Expr *Ref, const FunctionDecl *Function) {
  if (!namesAnnotated(Function) || (!ParameterDefault && inPattern()) ||
      Unevaluated || inSystemHeader(Ref->getBeginLoc()) ||
      templateParameterUse() || namedOnlyForCall(Function))
    return;
  reportNaming(Function, Ref->getBeginLoc());
}

/// \p Arguments with each pack's elements in its place: the written
/// arguments' positions.
static void flattenArguments(ArrayRef<TemplateArgument> Arguments,
                             llvm::SmallVectorImpl<TemplateArgument> &Out) {
  for (const TemplateArgument &Argument : Arguments)
    if (Argument.getKind() == TemplateArgument::Pack)
      flattenArguments(Argument.pack_elements(), Out);
    else
      Out.push_back(Argument);
}

/// Where \p Written refers to \p D: a name of it, of a template it is a
/// specialization of, or an overload set of its name, in the written
/// expression, past whatever wraps it (casts, `&`, parentheses); null when it
/// isn't found.
const Expr *CCastAwayConstAnalysis::referenceTo(const Expr *Written,
                                                const ValueDecl *D) const {
  if (!Written || !D)
    return nullptr;
  const auto *Function = dyn_cast<FunctionDecl>(D);
  const FunctionDecl *Primary =
      Function && Function->getPrimaryTemplate()
          ? Function->getPrimaryTemplate()->getTemplatedDecl()
          : nullptr;
  llvm::SmallVector<const Stmt *, 16> Work{Written};
  for (unsigned Steps = 0; !Work.empty() && Steps < 256; ++Steps) {
    const Stmt *S = Work.pop_back_val();
    if (!S)
      continue;
    const castaway::CNode Node = castaway::classify(S, Context);
    if ((Node.Kind == castaway::EKind::Name ||
         Node.Kind == castaway::EKind::Member) &&
        Node.Declared &&
        (Node.Declared->getCanonicalDecl() == D->getCanonicalDecl() ||
         (Primary && Node.Declared->getCanonicalDecl() ==
                         Primary->getCanonicalDecl())))
      return cast<Expr>(S);
    if (Node.Kind == castaway::EKind::Dependent && !Node.WrittenName.isEmpty() &&
        Node.WrittenName == D->getDeclName())
      return cast<Expr>(S);
    for (const Stmt *Child : childrenOnce(S))
      Work.push_back(Child);
  }
  return nullptr;
}

void CCastAwayConstAnalysis::judgeConvertedArguments(
    ArrayRef<TemplateArgument> Converted, ArrayRef<TemplateArgumentLoc> Written,
    const TemplateParameterList *Parameters, SourceLocation Fallback,
    const FunctionDecl *Called) {
  llvm::SmallVector<TemplateArgument, 4> Flat;
  flattenArguments(Converted, Flat);
  for (unsigned Index = 0; Index < Flat.size(); ++Index) {
    const TemplateArgument &Argument = Flat[Index];
    // The declaration a converted argument names: a declaration, or a
    // pointer or member pointer value of one.
    const ValueDecl *D = nullptr;
    QualType ParameterType;
    switch (Argument.getKind()) {
    case TemplateArgument::Declaration:
      D = Argument.getAsDecl();
      ParameterType = Argument.getParamTypeForDecl();
      break;
    case TemplateArgument::StructuralValue: {
      const APValue &Value = Argument.getAsStructuralValue();
      if (Value.isMemberPointer())
        D = Value.getMemberPointerDecl();
      else if (Value.isLValue())
        D = Value.getLValueBase().dyn_cast<const ValueDecl *>();
      ParameterType = Argument.getStructuralValueType();
      break;
    }
    // Nothing else names a declaration.
    case TemplateArgument::Null:
    case TemplateArgument::Type:
    case TemplateArgument::NullPtr:
    case TemplateArgument::Integral:
    case TemplateArgument::Template:
    case TemplateArgument::TemplateExpansion:
    case TemplateArgument::Expression:
    case TemplateArgument::Pack:
      break;
    }
    if (!D)
      continue;
    const auto *Function = dyn_cast<FunctionDecl>(D);
    const bool Naming = Function && namesAnnotated(Function) &&
                        !(Called && Called->getCanonicalDecl() ==
                                        Function->getCanonicalDecl());
    const bool View = !Function && declaredSlot(D) &&
                      !D->getType().isConstQualified();
    if (!Naming && !View)
      continue;
    // Where it is written: the written argument, or the default of the
    // template parameter it takes.
    SourceLocation Loc;
    const Expr *Reference = nullptr;
    if (Index < Written.size()) {
      if (Written[Index].getArgument().getKind() ==
          TemplateArgument::Expression)
        Reference = referenceTo(Written[Index].getSourceExpression(), D);
      Loc = Reference ? Reference->getBeginLoc() : Written[Index].getLocation();
    } else if (Parameters && Index < Parameters->size()) {
      if (const auto *Parameter =
              dyn_cast<NonTypeTemplateParmDecl>(Parameters->getParam(Index));
          Parameter && Parameter->hasDefaultArgument()) {
        Reference = referenceTo(
            Parameter->getDefaultArgument().getSourceExpression(), D);
        Loc = Reference ? Reference->getBeginLoc()
                        : Parameter->getDefaultArgument().getLocation();
      }
    }
    if (Loc.isInvalid())
      Loc = Fallback;
    if (inSystemHeader(Loc))
      continue;
    if (Naming) {
      reportNaming(Function, Loc);
      continue;
    }
    // A pointer to an annotated data member, or the address of an annotated
    // variable, made a template argument: a view, reported unless the
    // parameter's type keeps it const (decision 9, after the second audit).
    SourceLocation Note;
    const SourceLocation At = reportAt(Loc, &Note);
    const QualType Viewed = nextLevel(ParameterType, Context);
    if (!Viewed.isNull() && isConst(Viewed, Context)) {
      list(Reference, At, Reference, "declared-view", "not-a-site",
           "const-view");
      continue;
    }
    Check->report(At, declaredViewText(D), SM, Note);
    list(Reference, At, Reference, "declared-view", "reported",
         "reported:declared-view");
  }
}

bool CCastAwayConstAnalysis::integerOfPointerToConst(const Expr *I) {
  // An integer the integer walk traces to a pointer whose root holds const
  // at what it points to (after the fourth audit: an integer made from a
  // pointer to const given to inline assembly is given that pointer).
  if (!isIntegerType(I->getType()))
    return false;
  CIntegerAlternatives Alternatives;
  integerTerms(I, Alternatives);
  for (const CIntegerTerms &Terms : Alternatives)
    for (const Expr *Pointer : Terms.Pointers) {
      if (holdsPointerToConst(Pointer->getType(), Context))
        return true;
      CRoots Roots;
      pointerRoots(Pointer, Roots);
      for (const CRoot &Root : Roots)
        if (Root.CutOff || Root.ConstObject ||
            Root.Kind == ERoot::StringLiteral ||
            Root.Kind == ERoot::ConstTemporary ||
            (rootConstLevels(Root) & levelBit(1)))
          return true;
    }
  return false;
}

void CCastAwayConstAnalysis::judgeNotClassified(const Stmt *S) {
  if (inSystemHeader(S->getBeginLoc()) || inPattern())
    return;
  // What the check doesn't model: listed; reported where it is given what
  // holds a pointer to const, which it may read back without const unseen.
  const SourceLocation Loc = reportAt(S->getBeginLoc());
  bool Given = false;
  for (const Stmt *Child : S->children())
    if (const auto *Operand = dyn_cast_or_null<Expr>(Child);
        Operand && !Operand->isInstantiationDependent() &&
        (holdsPointerToConst(Operand->getType(), Context) ||
         integerOfPointerToConst(Operand)))
      Given = true;
  const std::string Detail = ("class:" + StringRef(S->getStmtClassName())).str();
  if (!Given || Unevaluated) {
    list(nullptr, Loc, nullptr, "not-classified", "not-a-site", Detail);
    return;
  }
  Check->report(Loc,
               "a pointer to const is given here to " +
                   std::string(S->getStmtClassName()) +
                   ", which the check doesn't analyse, so what it does with "
                   "its const can't be told; give it a pointer to non-const, "
                   "or keep it out of the construct",
               SM);
  list(nullptr, Loc, nullptr, "not-classified", "reported", Detail);
}

// ===========================================================================
// The facts the flow engine asks (CastAwayConstFacts.h)
// ===========================================================================

CCastAwayConstTrace CCastAwayConstAnalysis::trace(const Expr *Operand) {
  CCastAwayConstTrace Trace;
  if (!Operand)
    return Trace;
  CRoots Roots;
  if (Operand->isGLValue())
    castOperandRoots(Operand, /*Glvalue=*/true, Roots);
  else if (isPointerLike(Operand->getType(), Context))
    castOperandRoots(Operand, /*Glvalue=*/false, Roots);
  else if (isIntegerType(Operand->getType()))
    integerRoots(Operand, Roots);
  else
    Trace.bUntraced = true;
  for (const CRoot &Root : Roots) {
    switch (Root.Kind) {
    case ERoot::Declaration:
      // The declaration's own object; or what a reference declaration
      // refers to, which is the declaration's as well as an object the
      // trace can't tell (what it was bound to); what a pointer declaration
      // points to is not its object.
      if (!Root.CutOff && Root.Decl &&
          (Root.Level == 0 ||
           (Root.Level == 1 && Root.Decl->getType()->isReferenceType()))) {
        if (!llvm::is_contained(Trace.Declarations, Root.Decl))
          Trace.Declarations.push_back(Root.Decl);
        if (Root.Level == 0)
          continue;
      }
      Trace.bUntraced = true;
      continue;
    case ERoot::This:
    case ERoot::Constant:
    case ERoot::Narrow:
      // The object a member function is called on, null, an integer that
      // can't hold a pointer: no declaration, nothing unknown.
      if (Root.CutOff)
        Trace.bUntraced = true;
      continue;
    case ERoot::StringLiteral:
    case ERoot::ConstTemporary:
    case ERoot::Call:
    case ERoot::Integer:
    case ERoot::Other:
      break;
    }
    // No declaration: the check reports the cast unless it justifies the
    // root, as a place the function holds without const (a non-const
    // reference a call gives) whose declaration can't be told.
    CSite Site;
    Site.Kind = ESite::Cast;
    std::string Reason;
    if (justified(Root, 1, Site, CUse(), Reason)) {
      if (Reason == "place")
        Trace.bUntracedPlace = true;
    } else
      Trace.bUntraced = true;
  }
  return Trace;
}

bool castAwayConstCredited(const Decl *D, CCastAwayConstFacts &Facts,
                           ASTContext &Context) {
  return CCastAwayConstAnalysis(nullptr, Facts, Context).credited(D);
}

std::optional<unsigned> castHelperParameter(const FunctionDecl *Function,
                                            CCastAwayConstFacts &Facts,
                                            ASTContext &Context) {
  return CCastAwayConstAnalysis(nullptr, Facts, Context)
      .castHelperParameter(Function);
}

CCastAwayConstTrace castAwayConstTrace(const Expr *Operand, const Decl *Body,
                                       CCastAwayConstFacts &Facts,
                                       ASTContext &Context) {
  CCastAwayConstAnalysis Analysis(nullptr, Facts, Context);
  Analysis.Body = Body;
  Analysis.Designating = true;
  return Analysis.trace(Operand);
}

bool castAwayConstPeelsLocal(const VarDecl *Local, CCastAwayConstFacts &Facts,
                             ASTContext &Context) {
  return CCastAwayConstAnalysis(nullptr, Facts, Context).peeledLocal(Local);
}

CCastAwayConstOptions castAwayConstBuiltInOptions() {
  CCastAwayConstOptions BuiltIn;
  BuiltIn.CastsAwayConstFunctions = BuiltInCastsAwayConstFunctions.str();
  BuiltIn.ReadOnlyDeclarations = BuiltInReadOnlyDeclarations.str();
  BuiltIn.MemoryCopyFunctions = BuiltInMemoryCopyFunctions.str();
  BuiltIn.BitCastFunctions = BuiltInBitCastFunctions.str();
  BuiltIn.AddressResultFunctions = BuiltInAddressResultFunctions.str();
  return BuiltIn;
}

} // namespace clang::tidy::malterlib
