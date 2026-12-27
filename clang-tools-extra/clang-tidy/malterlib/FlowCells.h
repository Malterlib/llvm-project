//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCELLS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCELLS_H

#include "FlowContracts.h"
#include "FlowIR.h"
#include <functional>
#include <optional>
#include "clang/AST/ASTContext.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace clang::tidy::malterlib::flow {

class CTypeSummary;

/// K: an aggregate or array nested deeper than this is no cell kind but
/// memory (CONTRACTS.md §1.C.1), so no place has two names; the solver's
/// path limit.
constexpr unsigned CellDepthLimit = 6;
/// An aggregate or array with more cells than this is no cell kind but
/// memory, as one nested deeper than K (CONTRACTS.md §1.C.1): its cells are
/// a product over its array levels. More than four times the largest object
/// of the Malterlib7 gate corpus and of lit (45 cells, `struct utsname`).
constexpr unsigned CellCountLimit = 256;

/// What cells a frame object of a type has (CONTRACTS.md §1.C.1).
enum class ECellKind : uint8_t {
  /// None: memory, described by declarations.
  None,
  /// One cell: a pointer, number, enumeration, pointer to member, a
  /// reference's slot.
  Scalar,
  /// A simple aggregate: one cell per member, recursively.
  Aggregate,
  /// An array of scalars or simple aggregates: a cell per element below 8
  /// and one for any element.
  Array,
  /// A trusted handle: one cell for the whole object.
  Handle,
};

/// The cell kind of a frame object whose declared type is \p Type (the
/// root object's, never a subplace's); \p bTooDeep, when given, is set when
/// it is none only because it is nested deeper than K, \p bTooLarge when
/// only because it has more cells than CellCountLimit.
ECellKind cellKindOf(QualType Type, CTypeSummary *Types,
                     bool *bTooDeep = nullptr, bool *bTooLarge = nullptr);
/// Whether \p Type is a trusted handle (CONTRACTS.md §1.C.6): one cell.
bool isTrustedHandleType(QualType Type, CTypeSummary *Types);
/// Whether \p Type is a simple aggregate: trivially copyable, no base, no
/// union, no `mutable` member, no user-provided constructor, assignment or
/// destructor, every member a scalar, a simple aggregate or an array of
/// those.
bool isSimpleAggregate(QualType Type);
/// Whether an object of \p Type, which a constructor with a body in the unit
/// makes, can be a cell object (with the phase rows' lists): whatever its
/// operations (constructors,
/// assignments, destructor, `mutable` members, an empty or any other base),
/// every place of it has one name: no union (its members overlap), no
/// virtual base and no base twice in it (a member of a base is named on the
/// object, by its declaration, only when that base occurs once: LOWERING.md
/// §1), no anonymous struct or union member, an array member of a constant
/// size, and so for each base and member held by value.
bool isConstructedCellShape(QualType Type);
/// Whether an object of \p Type has more cells than CellCountLimit or is
/// nested deeper than CellDepthLimit: too large for the cells (NY18).
bool tooLargeForCells(QualType Type);
/// The data members of an object of \p Class as the cells name them: those
/// of each base (a non-virtual one, depth first, in declaration order; a
/// member of a base is named on the object), then its own.
void cellFields(const CXXRecordDecl *Class,
                llvm::SmallVectorImpl<const FieldDecl *> &Fields);
/// Whether \p Method is a trusted operation of the trusted handle it is a
/// member of (CONTRACTS.md §1.C.6): its copy and move constructors and
/// assignments, `++`, `--`, `+=`, `-=`, `f_Next`, `f_Prev`, a const member
/// function, a conversion function, its destructor.
bool isTrustedOperation(const FunctionDecl *Function, CTypeSummary *Types);
/// Whether \p Function is declared to return twice (`setjmp` and the like,
/// C4).
bool returnsTwice(const FunctionDecl *Function);
/// Whether \p Declared is one the declared list \p Names names by its
/// qualified name (`NMib::NConcurrency::fg_OnResume`: namespaces and classes,
/// a class template's specializations by the template's name, no inline or
/// anonymous namespace). The ONE place the flow core matches a declared
/// list; the lists become annotations in stage 2.
/// An actor call the binder models (CONTRACTS.md §2.0.4), by the
/// declarations of its call instruction: a call of `operator()` or `f_Call`
/// of an actor handle (`TCActor`, `TCWeakActor`, `TCDistributedActor` or a
/// class derived from one) given a non-static member function first, or of
/// its `f_Bind` / `f_BindByValue` specialized on one. Its arguments from
/// FirstOperand on are the member function's parameters in order.
struct CBoundCall {
  const FunctionDecl *Target = nullptr;
  unsigned FirstOperand = 0;
  /// `f_BindByValue`: the arguments copied at the bind.
  bool bCopies = false;
};
std::optional<CBoundCall> boundCallOf(const CInstruction &Instruction);
/// Whether operand \p iOperand of \p Instruction, an actor call the binder
/// models (boundCallOf), is an argument bound to a parameter of its target by
/// value or by reference to const: read, as a direct call of the target
/// reads it (CONTRACTS.md §1.C.2 row 8 (e)).
bool boundArgumentRead(const CInstruction &Instruction, unsigned iOperand);
/// Whether \p Record is an actor handle, `TCActor`, `TCWeakActor`,
/// `TCDistributedActor`, or a class derived from one.
bool isActorHandle(const CXXRecordDecl *Record);

bool hasQualifiedName(const NamedDecl *Declared,
                      llvm::ArrayRef<const char *> Names);

/// One cell-kind frame object of a root and what the pass decided of it.
struct CCellObject {
  /// The IR's place of the whole object (its root, no steps).
  unsigned Place = 0;
  ECellKind Kind = ECellKind::None;
  QualType Type;
  /// Taken: OPEN for the whole root; else EXACT.
  bool bTaken = false;
  /// What took it first: the row of the table, the instruction.
  std::string Row;
  unsigned Block = 0;
  unsigned Index = 0;
  bool bAtInstruction = false;
  /// A by-value parameter of the root (its content at entry is the
  /// caller's).
  bool bParameter = false;
  /// Taken by C3 (row 27) and also by an instruction of the table: what C3
  /// alone costs is the objects it took that no instruction does.
  bool bAlsoByInstruction = false;
  /// Declared `const`: EXACT whatever takes its address (CONTRACTS.md
  /// §1.C.1), so its address may be a value; the assertion allows that.
  bool bConst = false;
};

/// The decision of the pass (CONTRACTS.md §1.C.2) for one root.
struct CCellPlan {
  std::vector<CCellObject> Objects;
  /// Of each object, by its root (root kind, anchor, context).
  std::map<std::tuple<uint8_t, const void *, unsigned>, unsigned> ByRoot;
  /// The registers that mention an object (M(o), CONTRACTS.md §1.C.2):
  /// they may hold an EXACT cell's place or address (a conditional move of
  /// `&P`, a recognised move), which their uses are judged by.
  llvm::DenseSet<unsigned> Mentioning;
  /// The frame objects that would be of a cell kind but are nested deeper
  /// than K (memory).
  unsigned DeepObjects = 0;
  /// The frame objects that would be of a cell kind but have more cells than
  /// CellCountLimit (memory).
  unsigned LargeObjects = 0;
  /// Of the objects of a cell kind or too large: how many have at most each
  /// power of two of cells; the most cells one has, and its declaration.
  std::map<unsigned, unsigned> CellsUpTo;
  unsigned MaxObjectCells = 0;
  SourceLocation MaxObjectCellsAt;
  /// The cell-kind objects given to a `co_return`'s promise call, and of
  /// them those row 8 (d) exempts.
  unsigned CoreturnArguments = 0;
  unsigned CoreturnExempt = 0;
  /// The object \p Place is in, or -1.
  int objectOf(const CPlace &Place) const;
};

/// The pass that decides, before solving, which cell-kind frame objects are
/// taken (OPEN) and which aren't (EXACT): one switch over the instruction
/// kinds and operand positions of every instruction of every context of
/// the root's IR, no default.
/// \p ClosureReads (the phase rows): whether a closure's
/// roots only read a variable it captures by reference (D1b's closureWrites
/// false); its binding then takes nothing.
/// \p Held: whether the binding of a variable into a closure is of one that a
/// guard of this body holds and that does nothing to the variable
/// (CVerification::heldByGuards); it takes nothing either.
CCellPlan planCells(
    const CFunctionIR &IR, ASTContext &Context,
    const CContractResolver &Contracts, CTypeSummary *Types,
    std::function<bool(const CXXRecordDecl *, const VarDecl *)> ClosureReads =
        nullptr,
    std::function<bool(const CInstruction &)> Held = nullptr);

/// THE answer to "is a local only LENT to a call" (DEFINITION-2 2.1.7): whether
/// operand \p iOperand of the call or construct \p Made, by \p Callee made as
/// \p Form, gives the whole local \p Place, of type \p Type, to a parameter
/// that neither changes nor keeps it (CInstruction::LentOperands: const at the
/// parameter, not declared DMibCastsAwayConst nor DMibKeepsArgument), and
/// gives nothing back that can refer to it. A pointer cell (row 8 (f), row 9)
/// and an array of pointers ask it alike. \p bDeclaredSlots: the parameter is
/// an array of pointers declared DMibStaticStorage, into which the callee puts
/// only what is static; const or not, it is lent by its declaration. \p
/// bResultUnused: nothing uses the pointer or reference the call gives.
bool lentForTheCall(const CInstruction &Made, unsigned iOperand, unsigned Place,
                    QualType Type, const FunctionDecl *Callee, ECallForm Form,
                    bool bDeclaredSlots, bool bResultUnused,
                    const CFunctionIR &IR,
                    const CContractResolver &Contracts, ASTContext &Context,
                    CTypeSummary *Types);

/// Prints, of each cell-kind frame object of \p IR, EXACT or OPEN and what
/// took it first (DebugLowering `cells`).
void dumpCells(const CCellPlan &Plan, const CFunctionIR &IR,
               llvm::raw_ostream &Out, const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCELLS_H
