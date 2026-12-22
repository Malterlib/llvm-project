//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_MALTERLIBOPTIONS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_MALTERLIBOPTIONS_H

#include "../ClangTidyOptions.h"
#include "clang/Basic/LLVM.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/VirtualFileSystem.h"
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace clang::tidy::malterlib {

/// The option of a configuration that names the file of the Malterlib
/// options, which a configuration that enables a Malterlib check must set,
/// like `malterlib.OptionsFile: ../Core/ClangTidyOptions.yaml` in the
/// `.clang-tidy` of a module, relative to the directory of that file.
inline constexpr llvm::StringLiteral OptionsFileOption =
    "malterlib.OptionsFile";

/// The option of a configuration that makes the Malterlib checks attach their
/// fix-its, a boolean, false when it isn't set.
inline constexpr llvm::StringLiteral FixItsOption = "malterlib.FixIts";

/// Whether \p CheckOptions make the reports attach their fix-its
/// (FixItsOption): the option a boolean or a number; another value is told to
/// \p Invalid, by its key and message, and leaves them off.
bool fixesEnabled(
    const ClangTidyOptions::OptionMap &CheckOptions,
    llvm::function_ref<void(const std::string &Key, const std::string &Message)>
        Invalid);

/// Adds FixItsOption to the options a configuration can set
/// (--verify-config).
void collectFixesOption(llvm::StringSet<> &Collector);

/// Writes FixItsOption, when \p CheckOptions set it, into \p Opts
/// (--dump-config).
void storeFixesOption(const ClangTidyOptions::OptionMap &CheckOptions,
                      ClangTidyOptions::OptionMap &Opts);

/// The options of a Malterlib options file, by name, a list joined by `;`.
using COptionsFile = llvm::StringMap<std::string>;

/// The options of the file at \p Path, of the file system \p FS, or else of
/// the real one, read again when it changes. Null, with \p Error set, when it
/// can't be read or isn't a mapping of names to strings or sequences of
/// strings.
/// With \p Problems, also what is wrong with what the file has that the
/// checks ignore (validateOptionsFile): each a message naming the file, its
/// line, and the option or entry.
std::shared_ptr<const COptionsFile>
loadOptionsFile(StringRef Path, std::string &Error,
                llvm::vfs::FileSystem *FS = nullptr,
                std::vector<std::string> *Problems = nullptr);

/// Whether \p Key is an option the options file may set, by the one closed
/// list of them (OptionsFileKeys, MalterlibOptionsFile.rst names each): a
/// shared list of the vocabulary by its plain name, or an option of checks
/// by its plain name or with the name of a check that has it,
/// `malterlib-no-zero-bit-scan.Functions`.
bool isOptionsFileKey(StringRef Key);

/// What is wrong with \p Entry of the list option \p List (its plain name),
/// of a list whose entries are `Name=...`: OwnerTypes `Type=kind`,
/// ConstructionFunctions `Name=kind[,skip]`, EntryUnlinkingMethods
/// `Class::Name=Index,kind`, EntryGivingMethods `Class::Name[=key]`,
/// EntryAddingMethods `Class::Name=kind[,index]`, NodeStableContainers
/// `Name[=kind[,index]]`;
/// empty when it is well formed or the list has no such form. A malformed
/// entry is ignored where the list is read.
std::string entryFormatError(StringRef List, StringRef Entry);

/// The kind of a container of NodeStableContainers, which tells which of its
/// template arguments is its element.
enum class ENodeStableKind {
  /// `map`: the mapped value, the second argument by default.
  Map,
  /// `set`: the key, the first argument by default.
  Set,
  /// `list`: the data, the first argument by default.
  List,
};

/// Of an entry of NodeStableContainers, `Name=kind[,index]`, its kind and the
/// index of the template argument that is its element (the kind's default
/// unless written); none of an entry without a kind or a malformed one.
std::optional<std::pair<ENodeStableKind, unsigned>>
nodeStableKindOf(StringRef Entry);

/// \p Joined, entries of NodeStableContainers, as the names alone: the well
/// formed entries without their kinds, `;`-separated (what every reader that
/// matches a class against the list reads).
std::string nodeStableNames(StringRef Joined);

/// The list \p Base, `;`-separated, edited by \p Edit: each entry of \p Edit
/// is added unless the list has it, `-Name` removes Name, and `-*` removes all
/// the entries before it.
std::string editList(StringRef Base, StringRef Edit);

/// A list of names, kept with views of them.
class CNameList {
public:
  CNameList() = default;
  explicit CNameList(StringRef List);
  CNameList(const CNameList &) = delete;
  CNameList &operator=(const CNameList &) = delete;

  /// Whether \p Name, a bare name, is an entry or the last component of a
  /// qualified one (a check that matches by a bare name; a declaration is
  /// matched as written by isNamedAs).
  bool contains(StringRef Name) const {
    return Set.contains(Name) || LastComponents.contains(Name);
  }
  llvm::ArrayRef<StringRef> names() const { return Refs; }
  /// The list joined by `;`.
  StringRef joined() const { return Joined; }

private:
  std::string Joined;
  std::vector<std::string> Names;
  llvm::SmallVector<StringRef, 16> Refs;
  llvm::StringSet<> Set;
  llvm::StringSet<> LastComponents;
};

/// The names that the analyses the checks share know, of the options of the
/// configuration of the translation unit: what the language and the standard
/// library have, edited by the options file and the configuration.
struct CVocabulary {
  /// Each list by \p Resolve of its option name and its built-in names.
  explicit CVocabulary(
      llvm::function_ref<std::string(StringRef Name, StringRef BuiltIn)>
          Resolve);

  /// malterlib-actor-phase's KeptConstParameters: that a parameter by reference
  /// or pointer to const isn't kept beyond a call is verified in every body.
  /// Beside the lists, for what every check that asks whether a closure is in
  /// place must answer alike.
  bool KeptConstParameters = false;

  /// The names the language and the standard library have of the list of
  /// the option \p Name, the base of a check's own option of that name.
  static StringRef builtIn(StringRef Name);

  /// Calls \p Each with the name of the option of each list, and the list.
  void forEachList(
      llvm::function_ref<void(StringRef Name, const CNameList &List)> Each)
      const;

  /// The functions that move what they are given, `std::move` and
  /// `fg_Move`, by unqualified name.
  CNameList MoveFunctions;
  /// Those that forward it, `std::forward` and `fg_Forward`.
  CNameList ForwardFunctions;
  /// Those that exchange a value with another and give the old one,
  /// `std::exchange` and `fg_Exchange`.
  CNameList ExchangeFunctions;
  /// Those that swap two values, `std::swap` and `fg_Swap`.
  CNameList SwapFunctions;
  /// Those that give a copy of what they are given, `fg_TempCopy`.
  CNameList CopyFunctions;
  /// MoveFunctions and ForwardFunctions.
  CNameList MoveOrForwardFunctions;
  /// The callees that keep a closure alive while it runs, SafeCallees.
  CNameList SafeCallees;
  /// The classes whose member functions run a closure to completion before
  /// they return, BlockingCallees.
  CNameList BlockingCallees;
  /// The types that refer to data they don't own, ViewTypes.
  CNameList ViewTypes;
  /// The member functions that remove entries of a collection,
  /// RemovingMethods.
  CNameList RemovingMethods;
  /// The classes whose elements are held in them, fixed in number, like
  /// those of a built-in array, FixedArrayTypes.
  CNameList FixedArrayTypes;
  /// The entries of NodeStableContainers as written, well formed, each
  /// `Name` or `Name=kind[,index]` (nodeStableKindOf reads the kinds).
  CNameList NodeStableContainerEntries;
  /// The containers whose entries stay where they are when other entries are
  /// added or removed, NodeStableContainers, their names without the kinds:
  /// the base of the option of that name of the checks that have one.
  CNameList NodeStableContainers;
  /// The owners, each `Type=kind`, OwnerTypes: what keeps what it owns alive
  /// is a property of its type and the operation, never of how the type is
  /// written. Of `shared`, a copy and a move keep it, counting references;
  /// `weak` refers to what a shared one owns without keeping it; of
  /// `unique`, a move; of `buffer`, the data held in a buffer on the heap,
  /// a move gives the buffer to the one moved to, at the same address, and a
  /// copy, also one made of anything else, copies it; of `sharedbuffer`, a
  /// buffer whose copies share it, counting references, and copy it before
  /// they change it, a copy and a move keep it, and one made of anything
  /// else copies it.
  CNameList OwnerTypes;
  /// The types of OwnerTypes of each kind, by the kind.
  CNameList SharedOwnerTypes;
  CNameList WeakOwnerTypes;
  CNameList UniqueOwnerTypes;
  CNameList BufferOwnerTypes;
  CNameList SharedBufferOwnerTypes;
  /// The `pointer` kind: a pointer that refers to one object it doesn't own
  /// (a clearing pointer, `TCAutoClearPtr`): of malterlib-actor-phase's rows,
  /// it holds nothing of what it points to; no owner for every other rule.
  CNameList PointerOwnerTypes;
  /// The types that are named like a language's built-in types, which the
  /// naming checks take as such, BuiltinTypes.
  CNameList BuiltinTypes;
  /// The function objects that keep a callable and call it where they are
  /// called, on that thread, before the call returns,
  /// SynchronousFunctionTypes.
  CNameList SynchronousFunctionTypes;
  /// The names of the type aliases a collection declares what it holds by,
  /// ElementTypeAliases (the standard library's `value_type`, `mapped_type`,
  /// `element_type` and Malterlib's `CData`, `CValue`, `CChar`), and its key
  /// by, KeyTypeAliases (`key_type`, `CKey`). Read by the type summary of the
  /// flow engine of the annotation checks (CONTRACTS.md §3.3).
  CNameList ElementTypeAliases;
  CNameList KeyTypeAliases;
  /// The functions that construct an object of a class with the arguments
  /// they are given, in code of their own, ConstructionFunctions, each
  /// `Name=kind[,skip]`: the class is, by the kind, `class` what the result
  /// converts to (or the first template argument of the class of the result,
  /// `fg_Construct`), `template` the function's first template argument
  /// (`std::make_unique<T>`), `pointee` what its first argument points to
  /// (`std::construct_at`), `alias:Name` the member type `Name` of the class
  /// of the object a member function is called on (`value_type` of
  /// `std::vector::emplace_back`); the arguments past the first `skip` are
  /// the constructor's. Verified at the call, as a construction of that class
  /// with those arguments; inside, the construction is theirs.
  CNameList ConstructionFunctions;
  /// ConstructionFunctions parsed once: the qualified name, its last
  /// component, the arity of `Name/Arity` (-1: none) and what follows the
  /// `=`, each a reference into ConstructionFunctions.
  struct CConstructionEntry {
    llvm::StringRef Qualified, Last, Kind;
    int Arity = -1;
  };
  std::vector<CConstructionEntry> ConstructionEntries;
  /// The member functions of a list that unlink an entry from whatever list
  /// holds it, EntryUnlinkingMethods, each `Class::Name=Index,kind`: the
  /// parameter \p Index is given the entry, by `pointer` (`t_CData *`, `t_CData
  /// const *`) or by non-const `reference` (`t_CData &`); overloads whose
  /// parameter is of the other kind (a copy) aren't. Of TCLinkedList,
  /// `f_InsertAfter` / `f_InsertBefore` given an entry pointer (which unlink
  /// it first), `f_Remove` / `f_Extract` given an entry of another list.
  CNameList EntryUnlinkingMethods;
  /// The member functions of a listed container whose result is an entry of
  /// it (or a reference, pointer or iterator to one), EntryGivingMethods,
  /// each `Class::Name`: its lookups, TCMap's `f_FindEqual`, TCLinkedList's
  /// `f_GetFirst`; `Class::Name=key` of one whose result is an entry's key
  /// (TCMap's `f_FindSmallestKey`).
  CNameList EntryGivingMethods;
  /// The member functions of a listed container that add an entry,
  /// EntryAddingMethods, each `Class::Name=kind[,index]`: the kind `entry`
  /// when its result is the entry it added (TCMap's `operator[]`,
  /// TCLinkedList's `f_InsertLast`), `none` when it gives no entry; the
  /// parameter `index` (0 by default) is given the key it adds the entry by,
  /// of a container that has keys. The lists of the phase rule's entries.
  CNameList EntryAddingMethods;
  /// The member functions of an owner of OwnerTypes that give what it owns,
  /// besides its `operator*` and `operator->`, OwnerAccessMethods, each
  /// `Class::Name`: the standard owners' `get`, the framework's `f_Get`. Any
  /// other function of an owner gives what its body (or the contract) says.
  CNameList OwnerAccessMethods;
  /// The functions that run a callable they are given before they return and
  /// keep none, InPlaceCallees, each `Name[=Index[,Index]]` (the parameters
  /// that run it, 0 by default): `::std::apply`, `::std::invoke`,
  /// `::std::visit`, `::std::for_each=2`. A function written outside the
  /// project, which can't be annotated DMibRunsGivenFunctionInPlace: what it
  /// is given at those parameters is run in place, as at a parameter declared
  /// so (runsInPlaceParameter, the one place both checks ask).
  CNameList InPlaceCallees;
  /// What makes a guard that runs the closure it is given where the guard ends
  /// and not before, ScopeExitHelpers: a class whose `operator /` does, or a
  /// function. Only an entry with a whole qualified name, `::NMib::CHelper`,
  /// is taken so (listedScopeExit); the others are names for the thread-local
  /// checks.
  CNameList ScopeExitHelpers;
};

/// The vocabulary of the configuration of the checks that run on this thread,
/// which each check sets when it is made: the checks of a translation unit
/// share its configuration. Built-in names until a check sets one.
const CVocabulary &vocabulary();

/// Makes \p Vocabulary the one of this thread.
void setVocabulary(std::shared_ptr<const CVocabulary> Vocabulary);

/// Whether \p Name is that of a function that moves, forwards, exchanges or
/// swaps, of the vocabulary.
bool isMoveFunction(StringRef Name);
bool isForwardFunction(StringRef Name);
bool isExchangeFunction(StringRef Name);
bool isSwapFunction(StringRef Name);
bool isCopyFunction(StringRef Name);
bool isMoveOrForwardFunction(StringRef Name);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_MALTERLIBOPTIONS_H
