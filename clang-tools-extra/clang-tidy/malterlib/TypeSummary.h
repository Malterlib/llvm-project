//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARY_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARY_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace clang::tidy::malterlib::flow {

/// The kinds of a type (CONTRACTS.md §3.3), each a bit.
enum ETypeKind : uint32_t {
  KindScalar = 1u << 0,
  /// A data pointer, a pointer to a data member.
  KindPointer = 1u << 1,
  /// A pointer or reference to a function, a pointer to a member function.
  KindFunctionPointer = 1u << 2,
  KindReference = 1u << 3,
  KindArray = 1u << 4,
  KindClass = 1u << 5,
  KindUnion = 1u << 6,
  /// An iterator or a handle: a class with `operator*` or `operator->` that
  /// isn't an owner.
  KindHandle = 1u << 7,
  /// A view of the vocabulary (ViewTypes and the built-in ones).
  KindView = 1u << 8,
  /// An owner of any kind: of OwnerTypes, NodeStableContainers,
  /// FixedArrayTypes, or a built-in array.
  KindOwner = 1u << 9,
  /// An owner whose entries stay where they are, for the stability credit:
  /// the exclusive buffer kind laid out on the heap, NodeStableContainers,
  /// FixedArrayTypes.
  KindStableOwner = 1u << 10,
  KindClosure = 1u << 11,
  /// Callable itself: a closure, a function pointer or reference, a pointer
  /// to a member function, a class with a call operator or a conversion to
  /// a callable.
  KindCallable = 1u << 12,
  /// A coroutine type: of FutureTypes, one declaring or inheriting
  /// `promise_type`, one `std::coroutine_traits` is specialized for.
  KindCoroutine = 1u << 13,
  KindPolymorphic = 1u << 14,
};

/// The record of one canonical type (CONTRACTS.md §3).
struct CTypeRecord {
  QualType Type;
  uint32_t Kinds = 0;
  /// Why the summary refuses to answer for it (§3.1), empty when it answers.
  std::string Refused;
  /// What it holds directly by containment (§3.4): by-value members, bases,
  /// array elements, an owner's element and key types, template type
  /// arguments; canonical, unqualified.
  llvm::SmallVector<const clang::Type *, 4> Contained;
  /// The answers of the fixpoints over its group of types.
  bool bPlainData = false;
  bool bHoldsCallable = true;
  bool bCanRefer = true;
  bool bDeeplyStatic = false;
  /// Why it isn't deeply static: the member or type, and what about it.
  std::string NotStatic;
  bool bKindsDone = false;
  bool bPlainDone = false;
  bool bCallableDone = false;
  bool bReferDone = false;
  bool bStaticDone = false;
};

/// How a class's copy or move operation is made (§3.10).
enum class EOperationKind : uint8_t {
  /// Clang hasn't declared it: it would be implicit, and usable.
  NotDeclared,
  Deleted,
  Implicit,
  /// `= default`, in the class or out of line.
  Defaulted,
  /// Written by the user, with a definition in the translation unit.
  Written,
  /// Declared without a definition in the translation unit.
  Undefined,
};

/// What a copy or move operation does to what is held (§3.10).
enum class EOperationEffect : uint8_t {
  /// The source is trivially copyable and unchanged.
  Trivial,
  /// Every member it reaches through defaulted operations is replaced
  /// (assigned) or moved from.
  Memberwise,
  /// It stops at a member whose move copies (no move, a const member) or
  /// at a written operation.
  Stops,
  /// Written by the user, or not defined here: what it does can't be told.
  Opaque,
  Deleted,
};

struct COperation {
  EOperationKind Kind = EOperationKind::NotDeclared;
  EOperationEffect Effect = EOperationEffect::Opaque;
  const CXXMethodDecl *Declaration = nullptr;
};

/// The copy and move operations of a class as clang resolved them (§3.10).
struct CHolderOperations {
  COperation CopyConstructor;
  COperation MoveConstructor;
  COperation CopyAssignment;
  COperation MoveAssignment;
};

/// What a member function of an owner gives (§3.6).
enum class EAccessor : uint8_t {
  /// Not an accessor of an entry.
  None,
  /// Iterating: `begin`, `end` and their forms, which never give an entry.
  Iterating,
  /// An element (`Owned`).
  Element,
  /// A key (`Keys`).
  Key,
};

/// Of a collection's class and an element type, the pointer form's facts
/// (§3.11).
struct CCopiesOfEntries {
  /// Whether its key position can be told and its value_type aliases agree.
  bool bValid = true;
  /// The template type arguments that are keys: the element type or a
  /// class related to it, by value at the top level, not exempted.
  llvm::SmallVector<QualType, 2> Keys;
  /// Whether its own fields and bases hold the element type or a related
  /// class by value.
  bool bHoldsByValue = false;
};

/// The type summary (CONTRACTS.md §3): one memoized record per canonical
/// type, the answers of the predicates on cycles of types taken from the
/// fixpoint over each strongly connected group (no depth cap). It looks at
/// types and declarations only, never at a statement or an expression.
class CTypeSummary {
public:
  /// \p FutureTypes: the names of the future types, the FutureTypes option.
  CTypeSummary(ASTContext &Context,
               llvm::ArrayRef<std::string> FutureTypes = {"TCFuture",
                                                          "TCUnsafeFuture"});
  ~CTypeSummary();

  /// The record of \p Type, its kinds and its refusal.
  const CTypeRecord &of(QualType Type);

  bool refused(QualType Type) { return !of(Type).Refused.empty(); }
  bool is(QualType Type, ETypeKind Kind) { return of(Type).Kinds & Kind; }

  /// Plain data, the key (§3.5); refused: no.
  bool plainData(QualType Type);
  /// A callable anywhere in the containment closure (§3.4); refused: yes.
  bool holdsCallable(QualType Type);
  /// Whether a value of \p Type can refer to what isn't its own (§3.4, the
  /// can't-refer walk of list F); refused: yes.
  bool canRefer(QualType Type);
  /// Whether \p Holder holds \p Held by containment or can refer to it
  /// (§3.4); refused: yes.
  bool canHold(QualType Holder, QualType Held);
  /// Whether \p Type is \p Entry, derived from it, or a base of it (§3.4).
  bool relatedTo(QualType Type, QualType Entry);
  /// Whether an argument of type \p Argument can give back what is related
  /// to \p Entry (§3.4).
  bool canGiveBack(QualType Argument, QualType Entry);
  /// Whether the referent \p Referent is deeply static (§3.8): const, and
  /// every way of leaving it by containment declared safe; refused: no. \p
  /// Why, when given, tells why not.
  bool deeplyStatic(QualType Referent, std::string *Why = nullptr);
  /// Why the answer of plainData, holdsCallable or canRefer for \p Type is
  /// the one that refuses or finds (empty for the other answer): the leaf
  /// its fixpoint reached.
  std::string whyNotPlain(QualType Type);
  std::string whyCallable(QualType Type);
  std::string whyRefers(QualType Type);
  /// Every type \p Type holds by containment, transitively (§3.4).
  const llvm::DenseSet<const clang::Type *> &containmentOf(QualType Type);

  /// §3.6: what \p Method gives of the owner \p Owner.
  EAccessor accessorOf(const CXXMethodDecl *Method, QualType Owner);
  /// §3.3: whether \p Type is an iterator of the owner \p Owner: what its
  /// `begin` or `end` gives, or a class it declares that can be
  /// dereferenced.
  bool isIteratorOf(QualType Type, QualType Owner);
  /// §1.C.6: whether \p Type is a trusted handle: the result type of a
  /// declared owner's own `begin`, `end` or `f_GetIterator…`, but the
  /// destructive iterators.
  bool isTrustedHandle(QualType Type);
  /// §1.C.6: the element types of the declared owners whose `begin`, `end`
  /// or `f_GetIterator…` give the trusted handle \p Type (elementTypesOf),
  /// canonical and unqualified; none of a type that isn't one.
  void trustedHandleElements(QualType Type,
                             llvm::SmallVectorImpl<QualType> &Elements);
  /// §1.C.3, C2 (b): whether \p Method is one of a declared owner's own
  /// `begin`, `end` or `f_GetIterator…`, the accessors whose result types
  /// are the trusted handles.
  bool givesTrustedHandle(const CXXMethodDecl *Method);
  /// How many classes were found to hold their value themselves (declared
  /// `DMibReturnsPart()` on every `operator*` and `operator->`).
  unsigned valueHolderClasses() const;
  /// §3.7: whether no copy assignment, move assignment, move constructor,
  /// nor copy constructor that can change its source, can replace an object
  /// of \p Class.
  bool notReplaceable(const CXXRecordDecl *Class);
  /// §3.7 on a path: \p Derived and every class between it and \p Base,
  /// \p Base included, along the bases it is reached through.
  bool notReplaceableDownTo(const CXXRecordDecl *Derived,
                            const CXXRecordDecl *Base);
  /// §3.9: the class annotations, by the one reader.
  bool intrusiveLink(const CXXRecordDecl *Class);
  bool intrusiveCollection(const CXXRecordDecl *Class);
  /// §3.10.
  const CHolderOperations &operationsOf(const CXXRecordDecl *Class);
  /// §3.11.
  CCopiesOfEntries copiesOfEntries(const CXXRecordDecl *Collection,
                                   QualType Element);
  /// §3.12: whether \p Collection, bases included, has a const member
  /// function or operator giving a non-const slot of \p Element (`T *&`,
  /// `T **`).
  bool hasConstSlotMember(const CXXRecordDecl *Collection, QualType Element);

  /// Prints \p Type's record (the dump of the tests of the type summary).
  void dump(QualType Type, llvm::raw_ostream &Out);

  class CImpl;

private:
  std::unique_ptr<CImpl> Impl;
};

/// Whether \p Class is a destructive iterator, which owns and clears its
/// owner (CONTRACTS.md §1.C.6): by the flow core's declared names
/// (FlowCells.cpp).
bool isDestructiveIterator(const CXXRecordDecl *Class);

/// Gives \p Each the class types that `begin`, `end` and `f_GetIterator...`
/// of \p Class, the definition of a class that isn't a function's, give, but
/// the destructive iterators: what is trusted as a handle when \p Class is an
/// owner.
void eachIteratorGiven(const CXXRecordDecl *Class,
                       llvm::function_ref<void(QualType)> Each);

/// The text of an operation's kind and effect, for the dump.
llvm::StringRef operationKindName(EOperationKind Kind);
llvm::StringRef operationEffectName(EOperationEffect Effect);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARY_H
