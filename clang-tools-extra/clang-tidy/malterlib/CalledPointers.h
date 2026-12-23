//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CALLEDPOINTERS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CALLEDPOINTERS_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/SmallVector.h"

namespace clang::tidy::malterlib {

/// The parameters written in the declaration of a function pointer or a pointer
/// to member function (a variable, data member, parameter or alias of that type,
/// also of a reference to one or an array of them): their declarations carry the
/// parameter annotations of \p Declared's own declarator (D28), the way a
/// declared function's do. Empty when \p Declared isn't declared of such a type,
/// or its parameters aren't written.
llvm::ArrayRef<const ParmVarDecl *>
declaredPointerParameters(const ValueDecl *Declared);

/// The parameters that the argument \p iOperand of \p Call, a call that names
/// no callee, is given to by the declaration of each pointer that it can call
/// (of a conditional, one for each arm). The arguments are counted as the call's
/// operands are: of a call through a pointer to member the object is the first,
/// which is given to no parameter.
llvm::SmallVector<const ParmVarDecl *, 2>
calledPointerParameters(const CallExpr *Call, unsigned iOperand,
                        ASTContext &Context);

/// Whether \p Parameter, one of those (calledPointerParameters), is declared
/// `DMibKeepsArgument`: a call through the pointer keeps what it is given there.
bool pointerParameterKeeps(const ParmVarDecl *Parameter);

} // namespace clang::tidy::malterlib

#endif
