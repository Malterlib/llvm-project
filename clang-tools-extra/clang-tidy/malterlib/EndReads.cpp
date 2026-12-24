//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "EndReads.h"
#include "CoroutineUtils.h"
#include "FlowRules.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/SmallPtrSet.h"

namespace clang::tidy::malterlib {

using flow::canHoldView;

/// The last member on the way from the object of `this` to the part of it that
/// \p E names, by members and elements it holds by value, and in \p This
/// whether it names the object or such a part at all. The indexes on the way
/// are added to \p Rest, the members of unions to \p Unions.
static const ValueDecl *
partNamed(const Expr *E, bool &This, llvm::SmallVectorImpl<const Stmt *> &Rest,
          llvm::SmallVectorImpl<const FieldDecl *> &Unions) {
  const ValueDecl *Last = nullptr;
  This = false;
  while (E) {
    E = E->IgnoreParens();
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
      if (!Field)
        return nullptr;
      if (!Last)
        Last = Field;
      if (Field->getParent()->isUnion())
        Unions.push_back(Field);
      const Expr *Base = Member->getBase()->IgnoreParenImpCasts();
      // (By `->` only of the object itself.)
      if (Member->isArrow() && !isa<CXXThisExpr>(Base))
        return nullptr;
      // (What a reference member names isn't in it.)
      if (const auto *Around =
              dyn_cast<MemberExpr>(Member->getBase()->IgnoreParens());
          Around && Around->getMemberDecl()->getType()->isReferenceType())
        return nullptr;
      E = Base;
      continue;
    }
    if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
      const auto *Decay =
          dyn_cast<ImplicitCastExpr>(Element->getBase()->IgnoreParens());
      if (!Decay || Decay->getCastKind() != CK_ArrayToPointerDecay)
        return nullptr;
      Rest.push_back(Element->getIdx());
      E = Decay->getSubExpr();
      continue;
    }
    if (const auto *Deref = dyn_cast<UnaryOperator>(E);
        Deref && Deref->getOpcode() == UO_Deref) {
      E = Deref->getSubExpr()->IgnoreParenImpCasts();
      if (!isa<CXXThisExpr>(E))
        return nullptr;
      continue;
    }
    This = isa<CXXThisExpr>(E);
    return This ? Last : nullptr;
  }
  return nullptr;
}

/// Whether the conversion \p Cast goes to a base that is virtual: where that
/// is, the object says.
static bool toVirtualBase(const CastExpr *Cast) {
  return llvm::any_of(Cast->path(), [](const CXXBaseSpecifier *Base) {
    return Base->isVirtual();
  });
}

/// Whether \p Cast makes an address of what isn't one: a number, or storage
/// that is named as that of a number, of bytes or of code. (Not of a constant,
/// a sentinel, which holds none.)
static bool makesAddress(const CastExpr *Cast, const ASTContext &Context) {
  const Expr *From = Cast->getSubExpr();
  switch (Cast->getCastKind()) {
  case CK_IntegralToPointer:
    return From->isValueDependent() || !From->isIntegerConstantExpr(Context);
  case CK_LValueBitCast:
  case CK_LValueToRValueBitCast:
    return canHoldView(Cast->getType(), Context) &&
           (!canHoldView(From->getType(), Context) ||
            From->getType()->isArrayType());
  case CK_BitCast: {
    const QualType To = Cast->getType()->getPointeeType();
    QualType Of = From->getType()->getPointeeType();
    // (Through `void *`, what that was made of here.)
    if (!Of.isNull() && Of->isVoidType())
      Of = From->IgnoreParenCasts()->getType()->getPointeeType();
    if (To.isNull() || Of.isNull())
      return false;
    if (Of->isFunctionType())
      return !To->isFunctionType();
    if (To->isVoidType() || To->isFunctionType() || Of->isVoidType())
      return false;
    return canHoldView(To, Context) && !canHoldView(Of, Context);
  }
  default:
    return false;
  }
}

void readsAtEnd(const CXXDestructorDecl *Destructor, const ASTContext &Context,
                llvm::SmallVectorImpl<CEndRead> &Reads) {
  // A pointer member, or an element of an array of them: its value isn't used
  // but to be looked at or replaced where that is told below.
  auto Pointer = [&](const Expr *E, llvm::SmallVectorImpl<const Stmt *> &Rest) {
    bool bThis = false;
    llvm::SmallVector<const Stmt *, 2> Indexes;
    llvm::SmallVector<const FieldDecl *, 2> Unions;
    const ValueDecl *Member = partNamed(E, bThis, Indexes, Unions);
    if (!bThis || !Member || Member->getType()->isReferenceType() ||
        !E->getType()->isPointerType())
      return false;
    Rest.append(Indexes.begin(), Indexes.end());
    return true;
  };
  // Such a value, or the address of the object, which reads nothing of it.
  auto Loaded = [&](const Expr *E, llvm::SmallVectorImpl<const Stmt *> &Rest) {
    E = E->IgnoreParens();
    if (isa<CXXThisExpr>(E->IgnoreParenCasts()))
      return true;
    while (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
      switch (Cast->getCastKind()) {
      case CK_LValueToRValue:
        return Pointer(Cast->getSubExpr(), Rest);
      case CK_DerivedToBase:
      case CK_UncheckedDerivedToBase:
        if (toVirtualBase(Cast))
          return false;
        E = Cast->getSubExpr()->IgnoreParens();
        continue;
      case CK_NoOp:
      case CK_BitCast:
        E = Cast->getSubExpr()->IgnoreParens();
        continue;
      default:
        return false;
      }
    }
    return false;
  };
  // A part that can hold an address and isn't named as what does: bytes, or a
  // member of a union beside one that can.
  auto Hidden = [&](const ValueDecl *Member,
                    llvm::ArrayRef<const FieldDecl *> Unions) {
    const QualType Type = Member->getType();
    return (Type->isArrayType() && canHoldView(Type, Context) &&
            Context.getBaseElementType(Type)->isIntegralOrEnumerationType()) ||
           llvm::any_of(Unions, [&](const FieldDecl *Each) {
             return llvm::any_of(
                 Each->getParent()->fields(), [&](const FieldDecl *Beside) {
                   return Beside != Each &&
                          canHoldView(Beside->getType(), Context);
                 });
           });
  };
  llvm::SmallVector<const Stmt *, 32> Work{Destructor->getBody()};
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  while (!Work.empty()) {
    const Stmt *At = Work.pop_back_val();
    if (!At || !Seen.insert(At).second)
      continue;
    // Not evaluated (but the lengths of an array whose length isn't constant).
    if (const auto *Size = dyn_cast<UnaryExprOrTypeTraitExpr>(At);
        Size && Size->getTypeOfArgument()->isVariablyModifiedType()) {
      for (const Stmt *Child : Size->children())
        Work.push_back(Child);
      continue;
    }
    if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, TypeTraitExpr>(At))
      continue;
    llvm::SmallVector<const Stmt *, 4> Rest;
    if (const auto *Cast = dyn_cast<CastExpr>(At)) {
      if (makesAddress(Cast, Context))
        Reads.push_back({Cast, nullptr, false, /*bMadeAddress=*/true});
      // Tested, or not used.
      if (Cast->getCastKind() == CK_PointerToBoolean &&
          Loaded(Cast->getSubExpr(), Rest)) {
        Work.append(Rest.begin(), Rest.end());
        continue;
      }
      if (Cast->getCastKind() == CK_ToVoid &&
          (Loaded(Cast->getSubExpr(), Rest) ||
           Pointer(Cast->getSubExpr(), Rest))) {
        Work.append(Rest.begin(), Rest.end());
        continue;
      }
    }
    if (const auto *Binary = dyn_cast<BinaryOperator>(At)) {
      if (Binary->isComparisonOp()) {
        for (const Expr *Side : {Binary->getLHS(), Binary->getRHS()})
          if (Loaded(Side, Rest))
            Work.append(Rest.begin(), Rest.end());
          else
            Work.push_back(Side);
        continue;
      }
      if (Binary->getOpcode() == BO_Assign) {
        bool bThis = false;
        llvm::SmallVector<const FieldDecl *, 2> Unions;
        llvm::SmallVector<const Stmt *, 2> Indexes;
        const Expr *Into = Binary->getLHS();
        const ValueDecl *Member = partNamed(Into, bThis, Indexes, Unions);
        if (Pointer(Into, Rest) ||
            (bThis && Member && Into->getType()->isScalarType() &&
             Hidden(Member, Unions))) {
          Work.append(Indexes.begin(), Indexes.end());
          Work.push_back(Binary->getRHS());
          continue;
        }
      }
    }
    if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
      // (What captures the object can use it where it is called.)
      for (const LambdaCapture &Each : Lambda->captures())
        if (Each.capturesThis())
          Reads.push_back({Lambda, nullptr});
      Work.append(Lambda->capture_init_begin(), Lambda->capture_init_end());
      Work.push_back(Lambda->getBody());
      continue;
    }
    if (const auto *Block = dyn_cast<BlockExpr>(At)) {
      // (Its body isn't among its children.)
      if (Block->getBlockDecl()->capturesCXXThis())
        Reads.push_back({Block, nullptr});
      for (const BlockDecl::Capture &Each : Block->getBlockDecl()->captures())
        Work.push_back(Each.getCopyExpr());
      Work.push_back(Block->getBody());
      continue;
    }
    if (isa<CXXThisExpr>(At)) {
      Reads.push_back({cast<Expr>(At), nullptr});
      continue;
    }
    if (const auto *E = dyn_cast<Expr>(At);
        E && isa<MemberExpr, ArraySubscriptExpr>(E)) {
      // A static member, or its function, named by the object.
      if (const auto *Member = dyn_cast<MemberExpr>(E);
          Member &&
          isa<CXXThisExpr>(Member->getBase()->IgnoreParenImpCasts())) {
        const ValueDecl *Named = Member->getMemberDecl();
        const auto *Method = dyn_cast<CXXMethodDecl>(Named);
        if (isa<VarDecl, EnumConstantDecl>(Named) ||
            (Method && Method->isStatic()))
          continue;
      }
      bool bThis = false;
      llvm::SmallVector<const FieldDecl *, 2> Unions;
      const ValueDecl *Member = partNamed(E, bThis, Rest, Unions);
      if (bThis && Member) {
        const bool bHidden = Hidden(Member, Unions);
        if (Member->getType()->isReferenceType() || bHidden ||
            canHoldView(E->getType(), Context))
          Reads.push_back(
              {E, Member, bHidden && !E->getType()->isPointerType()});
        Work.append(Rest.begin(), Rest.end());
        continue;
      }
      // (What can refer in another union, where a number can have been put.)
      if (const auto *Other = dyn_cast<MemberExpr>(E))
        if (const auto *Field = dyn_cast<FieldDecl>(Other->getMemberDecl());
            Field && Field->getParent()->isUnion() &&
            canHoldView(Field->getType(), Context) &&
            llvm::any_of(Field->getParent()->fields(),
                         [&](const FieldDecl *Beside) {
                           return !canHoldView(Beside->getType(), Context);
                         }))
          Reads.push_back({E, nullptr, false, /*bMadeAddress=*/true});
    }
    for (const Stmt *Child : At->children())
      Work.push_back(Child);
  }
}

} // namespace clang::tidy::malterlib
