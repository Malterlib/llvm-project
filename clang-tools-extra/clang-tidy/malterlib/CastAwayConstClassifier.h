//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCLASSIFIER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCLASSIFIER_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Expr.h"
#include "clang/AST/OperationKinds.h"
#include "clang/AST/Stmt.h"
#include "clang/AST/TemplateBase.h"
#include "clang/AST/TypeLoc.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"

namespace clang::tidy::malterlib::castaway {

/// What a node is for malterlib-cast-away-const, the one table every walk of
/// the check asks (CONTRACTS §2.12, after the third audit): each class of
/// statement of clang's list, each cast kind and each operator is classified
/// once here, a switch or an overload for each with no default, so that one
/// clang adds doesn't compile until it is classified.
enum class EClass {
  /// Gives its operand on as it is: parentheses, cleanups, a default
  /// argument, a selection made at compile time.
  Wrapper,
  /// Converts its operand from one type to another (a cast of any kind).
  Conversion,
  /// Gives an entity its value from an expression: a variable, a member, an
  /// element, what is returned or thrown, what an assignment designates.
  Initialization,
  /// Calls a function, giving each argument to a parameter and the object it
  /// is called on to `this`.
  Call,
  /// Its operands aren't evaluated: nothing in them is a site.
  Unevaluated,
  /// Names a declaration or is a value of its own: a name, a member, `this`,
  /// a literal.
  Leaf,
  /// Computes from its operands, also through a pointer: arithmetic,
  /// comparisons, `*`, `&`, a subscript, a conditional, a comma.
  Operation,
  /// A statement that only orders its parts: blocks, branches, loops.
  Statement,
  /// Makes a closure: its captures are initialized here, its body is a
  /// function of its own.
  Closure,
  /// Only in a template's pattern, judged in each instantiation.
  Dependent,
  /// The syntactic form of what has a semantic one, which is walked instead.
  SyntacticForm,
  /// What the check doesn't model: reported where it is given a pointer to
  /// const, and listed.
  NotClassified,
};

/// The kind of a node, finer than its class.
enum class EKind {
  // Wrapper
  Paren,
  FullExpression,
  BindTemporary,
  OpaqueValue,
  SubstitutedParameter,
  DefaultArgument,
  DefaultInitializer,
  Selection,
  PseudoObject,
  Rewritten,
  Extension,
  StatementExpression,
  // Conversion
  Cast,
  // Initialization
  DeclarationStatement,
  InitList,
  ParenListInit,
  ArrayInitLoop,
  Return,
  Coreturn,
  Throw,
  InitializerList,
  New,
  Assignment,
  CompoundAssignment,
  CompoundLiteral,
  Temporary,
  DesignatedUpdate,
  // Call
  FunctionCall,
  Construction,
  InheritedConstruction,
  ObjCMessage,
  ObjCLiteral,
  // Unevaluated
  UnevaluatedOperand,
  // Leaf
  Name,
  Member,
  This,
  String,
  Null,
  Literal,
  VariableArgument,
  Ivar,
  // Operation
  Dereference,
  AddressOf,
  Subscript,
  Additive,
  Multiplicative,
  Shift,
  Bitwise,
  Comparison,
  Logical,
  LogicalNot,
  Comma,
  Conditional,
  Increment,
  UnaryArithmetic,
  RealImaginary,
  PointerToMember,
  Vector,
  Atomic,
  OffsetOf,
  Suspension,
  Destruction,
  EvaluatedQuery,
  // Statement
  Statement,
  // Closure
  Lambda,
  Block,
  // Dependent
  Dependent,
  // SyntacticForm
  SyntacticForm,
  // NotClassified
  NotClassified,
};

/// What a conversion (a cast kind) does with its operand.
enum class EConversion {
  /// The same object, or a pointer to it: to a base, to more or other
  /// qualifiers, a reinterpretation of the pointer.
  KeepObject,
  /// A load of what the glvalue designates.
  Load,
  /// A load of the bytes of the glvalue as another type (a bit cast).
  BitCastLoad,
  /// The address of an array's first element, or of a function.
  Decay,
  /// A pointer made from an integer (site 3).
  IntegerToPointer,
  /// An integer made from a pointer.
  PointerToInteger,
  /// An integer of another width or signedness.
  Integral,
  /// A null pointer.
  Null,
  /// A test.
  ToBoolean,
  /// Discarded.
  ToVoid,
  /// A constructor or a conversion function, which the operand is given to.
  UserDefined,
  /// A value put into a union member (C).
  ToUnion,
  /// A value of a number or vector type made from another.
  Numeric,
  /// Only in a template's pattern.
  Dependent,
  /// What the check doesn't model (HLSL).
  NotClassified,
};

/// How a cast is written.
enum class ECastSyntax {
  Implicit,
  CStyle,
  Functional,
  Const,
  Static,
  Reinterpret,
  Dynamic,
  Addrspace,
  BuiltinBitCast,
  ObjCBridged,
};

/// What a type with location is, for what it holds: the expressions of
/// `decltype` and `typeof`, which aren't evaluated, and the template
/// arguments of a specialization, which the converted ones tell.
enum class ETypeLoc {
  Plain,
  Unevaluated,
  Specialization,
};

/// What a type is for the level walk, the pointer tests and the position
/// comparison (after the fourth audit): each class of clang's list of types
/// classified once, an overload for each with no default, as the statements
/// are.
enum class EType {
  /// A level: what it points or refers to is the next level (ELevel).
  Level,
  /// Stands for another type, looked through (unwrapType): a typedef, an
  /// atomic, an attributed or parenthesized type, a deduced one, ...
  Wrapper,
  /// A record: positions are its bases and members.
  Record,
  /// An array: positions are its elements; the level walk goes on to its
  /// element.
  Array,
  /// A function: no level below it (a stated limit for its parameters).
  Function,
  /// Holds no level: a number, an enumeration, an Objective-C object.
  Leaf,
  /// Only in a template's pattern (or not yet deduced): judged in each
  /// instantiation.
  Dependent,
  /// What the check doesn't model: what it holds can't be told; reported
  /// where that matters, and listed.
  NotClassified,
};

/// The kind of a level.
enum class ELevel {
  None,
  Pointer,
  LValueReference,
  RValueReference,
  MemberPointer,
  BlockPointer,
  ObjCObjectPointer,
};

/// A type as the table classifies it.
struct CTypeNode {
  EType Kind = EType::NotClassified;
  ELevel Level = ELevel::None;
  /// What its location holds (classifyTypeLoc).
  ETypeLoc Location = ETypeLoc::Plain;
};

/// A node as the table classifies it, with what the walks take from it.
struct CNode {
  EKind Kind = EKind::NotClassified;
  /// The operand a wrapper, conversion or operation gives on or works on:
  /// the inner expression, the base of a member or subscript, the left of a
  /// binary operator, the true arm of a conditional (of `x ?: y`, x), the
  /// value of a statement expression, the condition of a statement, the
  /// object a member function with an implicit object is called on; null for
  /// none.
  const Expr *Operand = nullptr;
  /// The second operand: the right of a binary operator, the false arm of a
  /// conditional, the index of a subscript, the controlling expression of a
  /// generic selection (which isn't evaluated).
  const Expr *Second = nullptr;
  /// Of a name, a member, an ivar: what it names.
  const ValueDecl *Declared = nullptr;
  /// Of a member: through `->`; of a call's object (Operand): given by a
  /// pointer.
  bool Arrow = false;
  /// Of a call: how many of its arguments come before those its callee's
  /// parameters are given (the object of an operator member function).
  unsigned ArgumentShift = 0;
  /// Of a cast.
  EConversion Conversion = EConversion::NotClassified;
  bool Explicit = false;
  ECastSyntax Syntax = ECastSyntax::Implicit;
  /// Of a name or a member: the template arguments written for it.
  llvm::ArrayRef<TemplateArgumentLoc> Arguments;
  /// Of an overload set (a template argument as written): its name.
  DeclarationName WrittenName;
  /// Of a binary or unary operator.
  BinaryOperatorKind Binary = BO_Comma;
  UnaryOperatorKind Unary = UO_Extension;
  /// Of a statement with attributes: theirs, whose expressions aren't
  /// evaluated (`[[assume(...)]]`).
  llvm::ArrayRef<const Attr *> Attributes;
};

/// The node \p S, classified.
CNode classify(const Stmt *S, const ASTContext &Context);
/// Whether \p Child, a child of \p Parent (classified \p Node), isn't
/// evaluated: an operand of what is unevaluated; of a selection, what it
/// doesn't select (the arm `__builtin_choose_expr` doesn't choose, the
/// associations `_Generic` doesn't select, and their conditions), told by the
/// shared helper isUnevaluatedOperandOf, which the other checks use too. A
/// call of a builtin that doesn't evaluate its arguments is classified
/// unevaluated by the shared hasUnevaluatedOperands.
bool unevaluatedChild(const Stmt *Parent, const CNode &Node, const Stmt *Child);
/// The type \p T, classified (its class, not what it stands for).
CTypeNode classifyType(const Type *T);
/// What the wrapper \p T stands for, with \p T's own qualifiers; \p T itself
/// when it is no wrapper.
QualType unwrapType(QualType T, const ASTContext &Context);
/// \p T past every wrapper.
QualType unwrapAll(QualType T, const ASTContext &Context);
/// What the level \p T points or refers to; null when \p T is no level.
QualType levelPointee(QualType T);
/// The element of the array \p T; null when it is no array.
QualType arrayElement(QualType T);
llvm::StringRef typeKindName(EType Kind);
/// The class of \p Kind.
EClass classOf(EKind Kind);
/// The conversion a cast of kind \p Kind is.
EConversion conversionOf(CastKind Kind);
/// What \p TL holds.
ETypeLoc classifyTypeLoc(TypeLoc TL);

llvm::StringRef className(EClass Class);
llvm::StringRef kindName(EKind Kind);
llvm::StringRef conversionName(EConversion Conversion);

/// Every kind, in the order of the enumeration (for the table-driven test,
/// which lists each kind and its class from this same table).
llvm::ArrayRef<EKind> allKinds();

} // namespace clang::tidy::malterlib::castaway

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCLASSIFIER_H
