//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MalterlibOptions.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/YAMLParser.h"
#include <cstring>
#include <mutex>
#include <tuple>

namespace clang::tidy::malterlib {

namespace {

/// Every option the options file may set, the one closed list of them
/// (MalterlibOptionsFile.rst names each): its plain name, and the checks
/// that read it as their own option (`malterlib-<check>.Name`, without the
/// `malterlib-` prefix; `*` every check); a shared list of the vocabulary
/// with no check takes only its plain name.
struct COptionsFileKey {
  llvm::StringLiteral Name;
  llvm::StringLiteral Checks;
};
constexpr COptionsFileKey OptionsFileKeys[] = {
    // The shared lists of the vocabulary (CVocabulary).
    {"MoveFunctions", "parameter-ownership"},
    {"ForwardFunctions", ""},
    {"ExchangeFunctions", ""},
    {"SwapFunctions", ""},
    {"CopyFunctions", ""},
    {"SafeCallees", "coroutine-lambda-call"},
    {"BlockingCallees", ""},
    {"ViewTypes", "coroutine-reference-parameter"},
    {"RemovingMethods", "actor-phase"},
    {"FixedArrayTypes", ""},
    {"NodeStableContainers", "actor-phase;coroutine-actor-reference"},
    {"OwnerTypes", ""},
    {"BuiltinTypes", ""},
    {"SynchronousFunctionTypes", ""},
    {"ElementTypeAliases", ""},
    {"KeyTypeAliases", ""},
    {"ConstructionFunctions", ""},
    {"EntryUnlinkingMethods", ""},
    {"EntryGivingMethods", ""},
    {"EntryAddingMethods", ""},
    {"OwnerAccessMethods", ""},
    {"InPlaceCallees", ""},
    // The options of the checks.
    {"IteratorMethods", "actor-phase"},
    {"FreshKeyFunctions", "actor-phase;coroutine-actor-reference"},
    {"KeptConstParameters", "actor-phase"},
    {"OtherActorDispatchers", "actor-dispatch-this"},
    {"FutureTypes",
     "coroutine-lambda-call;coroutine-unsafe-this;coroutine-actor-reference"},
    {"CallbackLookupFunctions", "coroutine-actor-reference"},
    {"AllowedMemberTypes", "continue-running-on-actor"},
    {"AllowedTypes", "parameter-ownership"},
    {"CheckPointers", "coroutine-reference-parameter"},
    {"AddressResultFunctions", "cast-away-const"},
    {"BitCastFunctions", "cast-away-const"},
    {"CastsAwayConstFunctions", "cast-away-const"},
    {"MemoryCopyFunctions", "cast-away-const"},
    {"ReadOnlyDeclarations", "cast-away-const"},
    {"Enabled", "cast-away-const"},
    {"ThreadLocalFunctions",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ThreadLocalTypes",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ThreadLocalTemplates",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ThreadLocalScopeTypes",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ThreadLocalHandlerTypes",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ScopeExitHelpers",
     "thread-local-storage;coroutine-thread-local-reference"},
    {"ValueHolderTypes", "self-move"},
    {"SourceFirstTypes", "self-move"},
    {"SmartPointerTypes", "conceptual-prefix"},
    {"SmartPointerHandleTypes", "conceptual-prefix"},
    {"FunctionObjectTypes", "conceptual-prefix"},
    {"IteratorTypes", "conceptual-prefix"},
    {"ValueWrapperTypes", "conceptual-prefix"},
    {"FlagTypes", "conceptual-prefix"},
    {"IgnoredNames", "conceptual-prefix"},
    {"NotFunctionTypes", "conceptual-prefix"},
    {"NotFunctionObjectTypes", "conceptual-prefix"},
    {"OpaqueHandleTypes", "conceptual-prefix"},
    {"Functions", "no-zero-bit-scan"},
    {"CheckMacros", "no-zero-bit-scan"},
    {"AssumeMacros", "no-zero-bit-scan"},
    {"LowerCaseFunctions", "function-naming"},
    {"LowerCaseFreeFunctions", "function-naming"},
    {"LowerCaseTypes", "type-naming"},
    {"MinimumNameLength", "function-naming;type-naming"},
    {"DeclarationFileExtensions", "header-declarations-only"},
    {"OutOfClassFileExtensions", "header-declarations-only"},
    {"WorkLimit", "*"},
    // (Not the debugging options of the flow checks, `Debug...`: the checks
    // read them from their check options only, so in the file each is an
    // option no check reads.)
};

/// The scalar of \p Node, or none.
std::optional<std::string> scalarOf(llvm::yaml::Node *Node) {
  if (auto *Scalar = dyn_cast_or_null<llvm::yaml::ScalarNode>(Node)) {
    llvm::SmallString<64> Storage;
    return Scalar->getValue(Storage).str();
  }
  // Also a block scalar, `Name: >-` followed by the string.
  if (auto *Block = dyn_cast_or_null<llvm::yaml::BlockScalarNode>(Node))
    return Block->getValue().str();
  return std::nullopt;
}

/// Reads the options of \p Text, a mapping of names to strings, `Name: 'A;B'`,
/// or to sequences of strings, `Name: [A, B]`, which are joined by `;`.
std::shared_ptr<COptionsFile> parseOptionsFile(StringRef Text, StringRef Path,
                                               std::string &Error,
                                               std::vector<std::string> &Problems) {
  llvm::SourceMgr Manager;
  std::string Message;
  Manager.setDiagHandler(
      [](const llvm::SMDiagnostic &Diagnostic, void *Context) {
        auto &Out = *static_cast<std::string *>(Context);
        if (Out.empty())
          Out = Diagnostic.getMessage().str();
      },
      &Message);
  llvm::yaml::Stream Stream(Text, Manager);
  auto Options = std::make_shared<COptionsFile>();
  auto ParseError = [&] {
    Error = "can't parse '" + Path.str() + "'" +
            (Message.empty() ? std::string() : ": " + Message);
    return nullptr;
  };
  auto NotMapping = [&] {
    Error = "'" + Path.str() + "' is not a mapping of option names to values";
    return nullptr;
  };
  // Each document to its end, whose errors the parser finds as it reads it.
  // An empty one, or only comments, is none either: a mapping without
  // options is `{}`.
  unsigned Documents = 0;
  for (llvm::yaml::Document &Document : Stream) {
    if (++Documents > 1)
      continue;
    llvm::yaml::Node *Root = Document.getRoot();
    auto *Mapping = dyn_cast_or_null<llvm::yaml::MappingNode>(Root);
    if (!Mapping) {
      if (!Message.empty() || Stream.failed())
        return ParseError();
      return NotMapping();
    }
    for (llvm::yaml::KeyValueNode &Entry : *Mapping) {
      const std::optional<std::string> Name = scalarOf(Entry.getKey());
      if (!Name) {
        if (!Message.empty() || Stream.failed())
          return ParseError();
        Error = "an option name in '" + Path.str() + "' is not a string";
        return nullptr;
      }
      // What the checks would ignore without a word (validateOptionsFile):
      // an option no check reads, an entry of a `Name=...` list that isn't
      // one, each with its line.
      auto LineOf = [&](llvm::yaml::Node *Node) {
        return Node ? Manager.getLineAndColumn(Node->getSourceRange().Start)
                          .first
                    : 0u;
      };
      const unsigned KeyLine = LineOf(Entry.getKey());
      if (!isOptionsFileKey(*Name))
        Problems.push_back("the option '" + *Name + "' in '" + Path.str() +
                           "' (line " + std::to_string(KeyLine) +
                           ") is unknown: no check reads it, so it changes "
                           "nothing; correct its name (MalterlibOptionsFile."
                           "rst names every option) or remove it");
      const StringRef Plain =
          StringRef(*Name).contains('.') ? StringRef(*Name).rsplit('.').second
                                         : StringRef(*Name);
      auto CheckEntries = [&](StringRef Joined, unsigned Line) {
        llvm::SmallVector<StringRef, 8> Entries;
        Joined.split(Entries, ';', -1, /*KeepEmpty=*/false);
        for (StringRef Each : Entries) {
          Each = Each.trim();
          if (Each.empty() || Each.starts_with("-"))
            continue;
          if (const std::string Wrong = entryFormatError(Plain, Each);
              !Wrong.empty())
            Problems.push_back("the entry '" + Each.str() + "' of '" + *Name +
                               "' in '" + Path.str() + "' (line " +
                               std::to_string(Line) + ") is malformed: " +
                               Wrong + "; it is ignored");
        }
      };
      std::string Value;
      if (std::optional<std::string> Scalar = scalarOf(Entry.getValue())) {
        CheckEntries(*Scalar, KeyLine);
        Value = std::move(*Scalar);
      }
      else if (auto *Sequence = dyn_cast_or_null<llvm::yaml::SequenceNode>(
                   Entry.getValue())) {
        for (llvm::yaml::Node &Item : *Sequence) {
          const std::optional<std::string> Element = scalarOf(&Item);
          if (!Element) {
            if (!Message.empty() || Stream.failed())
              return ParseError();
            Error = "the option '" + *Name + "' in '" + Path.str() +
                    "' has an element that is not a string";
            return nullptr;
          }
          CheckEntries(*Element, LineOf(&Item));
          if (!Value.empty())
            Value += ';';
          Value += *Element;
        }
      } else {
        // Nor none, like a stray line read as a name, `[A]\n  B`; an empty
        // list is `[]`.
        if (!Message.empty() || Stream.failed())
          return ParseError();
        Error = "the option '" + *Name + "' in '" + Path.str() +
                "' is not a string or a sequence of strings";
        return nullptr;
      }
      if (!Options->try_emplace(*Name, std::move(Value)).second) {
        if (!Message.empty() || Stream.failed())
          return ParseError();
        Error =
            "the option '" + *Name + "' is given twice in '" + Path.str() + "'";
        return nullptr;
      }
    }
  }
  if (!Message.empty() || Stream.failed())
    return ParseError();
  if (Documents > 1) {
    Error = "'" + Path.str() + "' has more than one YAML document";
    return nullptr;
  }
  if (Documents == 0)
    return NotMapping();
  return Options;
}

thread_local std::shared_ptr<const CVocabulary> CurrentVocabulary;

} // namespace

std::shared_ptr<const COptionsFile>
loadOptionsFile(StringRef Path, std::string &Error, llvm::vfs::FileSystem *FS,
                std::vector<std::string> *Problems) {
  llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> Real;
  if (!FS) {
    Real = llvm::vfs::getRealFileSystem();
    FS = Real.get();
  }
  // Each file once while it stays the same, as the many threads clangd runs
  // read the same files, and again when it changes, which clangd then sees in
  // the next parse of a file.
  struct CLoaded {
    llvm::sys::fs::UniqueID ID;
    llvm::sys::TimePoint<> Modified;
    uint64_t Size = 0;
    std::shared_ptr<const COptionsFile> Options;
    std::string Error;
    std::vector<std::string> Problems;
  };
  static std::mutex Mutex;
  static llvm::StringMap<CLoaded> Loaded;
  llvm::ErrorOr<llvm::vfs::Status> Status = FS->status(Path);
  if (!Status) {
    Error = "can't read the Malterlib options file '" + Path.str() +
            "': " + Status.getError().message();
    return nullptr;
  }
  std::lock_guard<std::mutex> Lock(Mutex);
  auto [It, Inserted] = Loaded.try_emplace(Path);
  CLoaded &File = It->second;
  if (Inserted || File.ID != Status->getUniqueID() ||
      File.Modified != Status->getLastModificationTime() ||
      File.Size != Status->getSize()) {
    File.ID = Status->getUniqueID();
    File.Modified = Status->getLastModificationTime();
    File.Size = Status->getSize();
    File.Options = nullptr;
    File.Error.clear();
    File.Problems.clear();
    llvm::ErrorOr<std::unique_ptr<llvm::MemoryBuffer>> Text =
        FS->getBufferForFile(Path);
    if (!Text)
      File.Error = "can't read the Malterlib options file '" + Path.str() +
                   "': " + Text.getError().message();
    else
      File.Options = parseOptionsFile((*Text)->getBuffer(), Path, File.Error,
                                      File.Problems);
    // A read that failed is tried again next time.
    if (!Text)
      File.Size = ~uint64_t(0);
  }
  Error = File.Error;
  if (Problems && File.Options)
    *Problems = File.Problems;
  return File.Options;
}

bool isOptionsFileKey(StringRef Key) {
  StringRef Check;
  StringRef Name = Key;
  if (Key.starts_with("malterlib-") && Key.contains('.'))
    std::tie(Check, Name) = Key.drop_front(strlen("malterlib-")).split('.');
  for (const COptionsFileKey &Known : OptionsFileKeys) {
    if (Known.Name != Name)
      continue;
    if (Check.empty())
      return true;
    llvm::SmallVector<StringRef, 4> Checks;
    Known.Checks.split(Checks, ';', -1, /*KeepEmpty=*/false);
    return llvm::is_contained(Checks, Check) ||
           llvm::is_contained(Checks, "*");
  }
  return false;
}

std::string entryFormatError(StringRef List, StringRef Entry) {
  const auto [Name, Rest] = Entry.split('=');
  const bool HasValue = Entry.contains('=');
  if (List == "OwnerTypes") {
    if (!HasValue || Name.trim().empty())
      return "an owner is 'Type=kind'";
    if (!llvm::is_contained({StringRef("shared"), StringRef("weak"),
                             StringRef("unique"), StringRef("buffer"),
                             StringRef("sharedbuffer"), StringRef("pointer")},
                            Rest.trim()))
      return "the kind '" + Rest.trim().str() +
             "' is none of shared, weak, unique, buffer, sharedbuffer, pointer";
    return {};
  }
  if (List == "ConstructionFunctions") {
    if (!HasValue || Name.trim().empty())
      return "a construction function is 'Name=kind[,skip]'";
    const auto [Kind, Skip] = Rest.split(',');
    const StringRef Trimmed = Kind.trim();
    if (!llvm::is_contained({StringRef("class"), StringRef("template"),
                             StringRef("pointee")},
                            Trimmed) &&
        !(Trimmed.starts_with("alias:") &&
          !Trimmed.drop_front(strlen("alias:")).trim().empty()))
      return "the kind '" + Trimmed.str() +
             "' is none of class, template, pointee, alias:Name";
    unsigned Number = 0;
    if (Rest.contains(',') && Skip.trim().getAsInteger(10, Number))
      return "the skip '" + Skip.trim().str() + "' is not a number";
    return {};
  }
  if (List == "NodeStableContainers") {
    if (!HasValue)
      return {};
    if (Name.trim().empty())
      return "a container is 'Name' or 'Name=kind[,index]'";
    const auto [Kind, Index] = Rest.split(',');
    if (!llvm::is_contained({StringRef("map"), StringRef("set"),
                             StringRef("list")},
                            Kind.trim()))
      return "the kind '" + Kind.trim().str() + "' is none of map, set, list";
    unsigned Number = 0;
    if (Rest.contains(',') && Index.trim().getAsInteger(10, Number))
      return "the index '" + Index.trim().str() + "' is not a number";
    return {};
  }
  if (List == "EntryUnlinkingMethods") {
    if (!HasValue || !Name.trim().contains("::"))
      return "an unlinking function is 'Class::Name=Index,kind'";
    const auto [Index, Kind] = Rest.split(',');
    unsigned Number = 0;
    if (Index.trim().getAsInteger(10, Number))
      return "the index '" + Index.trim().str() + "' is not a number";
    if (Kind.trim() != "pointer" && Kind.trim() != "reference")
      return "the kind '" + Kind.trim().str() +
             "' is neither pointer nor reference";
    return {};
  }
  if (List == "EntryGivingMethods") {
    if ((HasValue && Rest.trim() != "key") || !Name.trim().contains("::"))
      return "an entry-giving function is 'Class::Name[=key]'";
    return {};
  }
  if (List == "OwnerAccessMethods") {
    if (HasValue || !Name.trim().contains("::"))
      return "an owner's access is 'Class::Name'";
    return {};
  }
  if (List == "InPlaceCallees") {
    if (Name.trim().empty())
      return "a function that runs a callable in place is 'Name[=Index[,Index]]'";
    if (HasValue) {
      llvm::SmallVector<StringRef, 4> Indexes;
      Rest.split(Indexes, ',');
      for (StringRef Index : Indexes) {
        unsigned Number = 0;
        if (Index.trim().getAsInteger(10, Number))
          return "the index '" + Index.trim().str() + "' is not a number";
      }
    }
    return {};
  }
  if (List == "EntryAddingMethods") {
    if (!HasValue || !Name.trim().contains("::"))
      return "an adding function is 'Class::Name=kind[,index]'";
    const auto [Kind, Index] = Rest.split(',');
    if (Kind.trim() != "entry" && Kind.trim() != "none")
      return "the kind '" + Kind.trim().str() + "' is neither entry nor none";
    unsigned Number = 0;
    if (Rest.contains(',') && Index.trim().getAsInteger(10, Number))
      return "the index '" + Index.trim().str() + "' is not a number";
    return {};
  }
  return {};
}

/// \p Joined, a list of \p List, without its malformed entries
/// (entryFormatError).
static std::string wellFormed(StringRef List, std::string Joined) {
  llvm::SmallVector<StringRef, 16> Entries;
  StringRef(Joined).split(Entries, ';', -1, /*KeepEmpty=*/false);
  std::string Kept;
  for (StringRef Each : Entries) {
    if (!entryFormatError(List, Each.trim()).empty())
      continue;
    if (!Kept.empty())
      Kept += ';';
    Kept += Each.str();
  }
  return Kept;
}

std::optional<std::pair<ENodeStableKind, unsigned>>
nodeStableKindOf(StringRef Entry) {
  if (!Entry.contains('=') ||
      !entryFormatError("NodeStableContainers", Entry.trim()).empty())
    return std::nullopt;
  const auto [Kind, Index] = Entry.split('=').second.split(',');
  std::pair<ENodeStableKind, unsigned> Of;
  if (Kind.trim() == "map")
    Of = {ENodeStableKind::Map, 1};
  else if (Kind.trim() == "set")
    Of = {ENodeStableKind::Set, 0};
  else
    Of = {ENodeStableKind::List, 0};
  if (!Index.trim().empty())
    Index.trim().getAsInteger(10, Of.second);
  return Of;
}

std::string nodeStableNames(StringRef Joined) {
  llvm::SmallVector<StringRef, 16> Entries;
  Joined.split(Entries, ';', -1, /*KeepEmpty=*/false);
  std::string Names;
  for (StringRef Each : Entries) {
    Each = Each.trim();
    if (Each.empty() ||
        !entryFormatError("NodeStableContainers", Each).empty())
      continue;
    if (!Names.empty())
      Names += ';';
    Names += Each.split('=').first.trim().str();
  }
  return Names;
}

std::string editList(StringRef Base, StringRef Edit) {
  llvm::SmallVector<StringRef, 32> Entries;
  Base.split(Entries, ';', -1, /*KeepEmpty=*/false);
  llvm::SmallVector<StringRef, 16> Edits;
  Edit.split(Edits, ';', -1, /*KeepEmpty=*/false);
  for (StringRef Entry : Edits) {
    Entry = Entry.trim();
    if (Entry.empty())
      continue;
    if (Entry == "-*")
      Entries.clear();
    else if (Entry.consume_front("-"))
      llvm::erase(Entries, Entry);
    else if (!llvm::is_contained(Entries, Entry))
      Entries.push_back(Entry);
  }
  return llvm::join(Entries, ";");
}

CNameList::CNameList(StringRef List) : Joined(List.str()) {
  llvm::SmallVector<StringRef, 32> Split;
  StringRef(Joined).split(Split, ';', -1, /*KeepEmpty=*/false);
  for (StringRef Name : Split)
    Names.push_back(Name.trim().str());
  for (const std::string &Name : Names) {
    Refs.push_back(Name);
    Set.insert(Name);
    // (A qualified entry's last component, for contains by a bare name.)
    if (const size_t Last = StringRef(Name).rfind("::");
        Last != StringRef::npos)
      LastComponents.insert(StringRef(Name).substr(Last + 2));
  }
}

namespace {

/// The lists of the vocabulary with the names the language and the standard
/// library have.
constexpr std::pair<llvm::StringLiteral, llvm::StringLiteral> BuiltInLists[] = {
    // (Qualified, the standard's and the framework's real functions; a check
    // that matches by a bare name takes an entry's last component, the phase
    // rows match each entry as written.)
    {"MoveFunctions", "::std::move;::NMib::fg_Move"},
    {"ForwardFunctions", "::std::forward;::NMib::fg_Forward"},
    {"ExchangeFunctions", "::std::exchange"},
    {"SwapFunctions", "::std::swap"},
    {"CopyFunctions", ""},
    {"SafeCallees", ""},
    {"BlockingCallees", ""},
    {"ViewTypes", "std::span;std::basic_string_view;std::initializer_list"},
    {"RemovingMethods",
     "erase;clear;pop_back;pop_front;swap;extract;resize;erase_after;remove;"
     "remove_if;unique;assign;splice;splice_after"},
    {"FixedArrayTypes", "std::array"},
    {"NodeStableContainers",
     "std::map;std::set;std::multimap;std::multiset;std::list;"
     "std::forward_list;NMib::NContainer::TCMap=map;"
     "NMib::NContainer::TCSet=set;NMib::NContainer::TCMapWithPool=map;"
     "NMib::NContainer::TCSetWithPool=set;NMib::NContainer::TCLinkedList=list"},
    // The framework's clearing pointers
    // (Storage/Source/Malterlib_Storage_Pointer.h), of the `pointer` kind.
    {"OwnerTypes", "std::shared_ptr=shared;std::weak_ptr=weak;"
                   "std::unique_ptr=unique;std::vector=buffer;"
                   "std::basic_string=buffer;"
                   "NMib::NStorage::TCAutoClearPtr=pointer;"
                   "NMib::NStorage::TCAutoClearPtrDebug=pointer"},
    {"BuiltinTypes", "bool;void;char;char8_t;char16_t;char32_t;wchar_t;short;"
                     "int;long;float;double;signed;unsigned"},
    {"SynchronousFunctionTypes",
     "std::function;std::move_only_function;std::copyable_function;"
     "std::function_ref"},
    {"ElementTypeAliases",
     "value_type;mapped_type;element_type;CData;CValue;CChar"},
    {"KeyTypeAliases", "key_type;CKey"},
    // The framework's actor constructions
    // (Concurrency/Source/Actor/Malterlib_Concurrency_Manager.h,
    // DistributedActor/Malterlib_Concurrency_DistributedActor.h): the actor
    // class, the first template argument, made with the arguments past the
    // holder's construction or the distribution manager.
    {"ConstructionFunctions",
     "NMib::fg_Construct=class;NMib::fg_ConstructObject=template,1;"
     "NMib::NConcurrency::fg_ConstructActor/0=template;"
     "NMib::NConcurrency::fg_ConstructActor/1=template,1;"
     "NMib::NConcurrency::fg_ConstructDistributedActor=template,1;"
     "NMib::NConcurrency::CActorDistributionManagerHolder::f_ConstructActor/0="
     "template;"
     "std::construct_at=pointee,1;std::make_unique=template;"
     "std::make_shared=template;std::allocate_shared=template,1;"
     "std::vector::emplace_back=alias:value_type;"
     "std::vector::emplace=alias:value_type,1;"
     "std::deque::emplace_back=alias:value_type;"
     "std::deque::emplace_front=alias:value_type;"
     "std::list::emplace_back=alias:value_type;"
     "std::list::emplace_front=alias:value_type;"
     "std::optional::emplace=alias:value_type;"
     "std::map::try_emplace=alias:mapped_type,1;"
     "std::unordered_map::try_emplace=alias:mapped_type,1"},
    {"EntryUnlinkingMethods",
     "NMib::NContainer::TCLinkedList::f_InsertAfter=0,pointer;"
     "NMib::NContainer::TCLinkedList::f_InsertBefore=0,pointer"},
    {"EntryGivingMethods",
     "NMib::NContainer::TCMap::f_FindEqual;"
     "NMib::NContainer::TCMap::f_FindSmallestGreaterThanEqual;"
     "NMib::NContainer::TCMap::f_FindLargestLessThanEqual;"
     "NMib::NContainer::TCMap::f_FindSmallest;"
     "NMib::NContainer::TCMap::f_FindLargest;"
     "NMib::NContainer::TCMap::f_FindAny;"
     "NMib::NContainer::TCMap::f_FindSmallestKey=key;"
     "NMib::NContainer::TCMap::f_FindLargestKey=key;"
     "NMib::NContainer::TCMap::f_FindAnyKey=key;"
     "NMib::NContainer::TCMap::operator[];"
     "NMib::NContainer::TCLinkedList::f_GetFirst;"
     "NMib::NContainer::TCLinkedList::f_GetLast;"
     "std::map::find;std::map::lower_bound;std::map::upper_bound;std::map::at;"
     "std::multimap::find;std::multimap::lower_bound;"
     "std::multimap::upper_bound;std::set::find;std::set::lower_bound;"
     "std::set::upper_bound;std::multiset::find;std::multiset::lower_bound;"
     "std::multiset::upper_bound;std::list::front;std::list::back;"
     "std::forward_list::front"},
    // Besides `operator*` and
    // `operator->` of every owner: the standard owners' `get` and the
    // framework's `f_Get` (Storage/Source/Malterlib_Storage_Pointer.h,
    // Malterlib_Storage_UniquePointer.h: `t_CType *f_Get() const`).
    {"OwnerAccessMethods", "std::shared_ptr::get;std::unique_ptr::get;"
                           "NMib::NStorage::TCSharedPointer::f_Get;"
                           "NMib::NStorage::TCUniquePointer::f_Get"},
    // The standard library's functions that call a callable they are given
    // before they return and keep none, `Name=Index[,Index]`: the parameter(s)
    // that run it (0 when the entry names none).
    {"InPlaceCallees",
     "::std::apply;::std::invoke;::std::invoke_r;::std::visit;"
     "::std::for_each=2;::std::for_each_n=2;::std::find_if=2;"
     "::std::find_if_not=2;::std::any_of=2;::std::all_of=2;"
     "::std::none_of=2;::std::count_if=2;::std::sort=2;"
     "::std::stable_sort=2;::std::remove_if=2;::std::partition=2"},
    // The framework's scope exits (Core/Source/Malterlib_Core_OnScopeExit.h
    // and its Catch and Shared ones,
    // Concurrency/Source/Actor/Malterlib_Concurrency_Manager.hpp).
    {"ScopeExitHelpers",
     "::NMib::COnScopeExitHelper;::NMib::COnScopeExitHelperWithException;"
     "::NMib::COnScopeExitCatchHelper;::NMib::COnScopeExitSharedHelper;"
     "::NMib::COnScopeExitSharedWithExceptionHelper;"
     "::NMib::NConcurrency::COnScopeExitActorHelper;"
     "::NMib::NConcurrency::COnScopeExitActorHelperWithActor;"
     "::NMib::fg_OnScopeExit;::NMib::fg_OnScopeExitCatch;"
     "::NMib::fg_OnScopeExitShared"},
    {"EntryAddingMethods",
     "NMib::NContainer::TCMap::operator[]=entry;"
     "NMib::NContainer::TCMap::operator()=entry;"
     "NMib::NContainer::TCMap::f_Insert=entry;"
     "NMib::NContainer::TCMap::f_InsertOrAssign=entry;"
     "NMib::NContainer::TCSet::operator[]=entry;"
     "NMib::NContainer::TCLinkedList::f_Insert=entry;"
     "NMib::NContainer::TCLinkedList::f_InsertFirst=entry;"
     "NMib::NContainer::TCLinkedList::f_InsertLast=entry;"
     "NMib::NContainer::TCLinkedList::f_InsertAfter=entry;"
     "NMib::NContainer::TCLinkedList::f_InsertBefore=entry;"
     "NMib::NContainer::TCLinkedList::f_Push=entry;"
     "std::map::operator[]=entry;std::map::try_emplace/1=entry;"
     "std::map::try_emplace/2=entry,1;std::map::insert_or_assign/2=entry;"
     "std::map::insert_or_assign/3=entry,1;std::map::insert=entry;"
     "std::map::emplace=entry;std::map::emplace_hint=entry,1;"
     "std::multimap::insert=entry;std::multimap::emplace=entry;"
     "std::multimap::emplace_hint=entry,1;std::set::insert=entry;"
     "std::set::emplace=entry;std::set::emplace_hint=entry,1;"
     "std::multiset::insert=entry;std::multiset::emplace=entry;"
     "std::multiset::emplace_hint=entry,1;std::list::insert=entry,1;"
     "std::list::emplace=entry,1;std::list::emplace_back=entry;"
     "std::list::emplace_front=entry;std::list::push_back=none;"
     "std::list::push_front=none;std::forward_list::insert_after=entry,1;"
     "std::forward_list::emplace_after=entry,1;"
     "std::forward_list::emplace_front=entry;"
     "std::forward_list::push_front=none"},
};

} // namespace

/// The types of \p Owners, `Type=kind` each, of the kind \p Kind, joined by
/// `;`.
static std::string ownersOfKind(const CNameList &Owners, StringRef Kind) {
  std::string Types;
  for (StringRef Entry : Owners.names()) {
    const auto [Type, Of] = Entry.rsplit('=');
    if (Of.trim() != Kind)
      continue;
    if (!Types.empty())
      Types += ';';
    Types += Type.trim();
  }
  return Types;
}

StringRef CVocabulary::builtIn(StringRef Name) {
  for (const auto &[List, Names] : BuiltInLists)
    if (List == Name)
      return Names;
  llvm_unreachable("not a list of the vocabulary");
}

CVocabulary::CVocabulary(
    llvm::function_ref<std::string(StringRef Name, StringRef BuiltIn)> Resolve)
    : MoveFunctions(Resolve("MoveFunctions", builtIn("MoveFunctions"))),
      ForwardFunctions(
          Resolve("ForwardFunctions", builtIn("ForwardFunctions"))),
      ExchangeFunctions(
          Resolve("ExchangeFunctions", builtIn("ExchangeFunctions"))),
      SwapFunctions(Resolve("SwapFunctions", builtIn("SwapFunctions"))),
      CopyFunctions(Resolve("CopyFunctions", builtIn("CopyFunctions"))),
      MoveOrForwardFunctions(
          editList(MoveFunctions.joined(), ForwardFunctions.joined())),
      SafeCallees(Resolve("SafeCallees", builtIn("SafeCallees"))),
      BlockingCallees(Resolve("BlockingCallees", builtIn("BlockingCallees"))),
      ViewTypes(Resolve("ViewTypes", builtIn("ViewTypes"))),
      RemovingMethods(Resolve("RemovingMethods", builtIn("RemovingMethods"))),
      FixedArrayTypes(Resolve("FixedArrayTypes", builtIn("FixedArrayTypes"))),
      NodeStableContainerEntries(wellFormed(
          "NodeStableContainers",
          Resolve("NodeStableContainers", builtIn("NodeStableContainers")))),
      NodeStableContainers(nodeStableNames(NodeStableContainerEntries.joined())),
      OwnerTypes(wellFormed("OwnerTypes", Resolve("OwnerTypes", builtIn("OwnerTypes")))),
      SharedOwnerTypes(ownersOfKind(OwnerTypes, "shared")),
      WeakOwnerTypes(ownersOfKind(OwnerTypes, "weak")),
      UniqueOwnerTypes(ownersOfKind(OwnerTypes, "unique")),
      BufferOwnerTypes(ownersOfKind(OwnerTypes, "buffer")),
      SharedBufferOwnerTypes(ownersOfKind(OwnerTypes, "sharedbuffer")),
      PointerOwnerTypes(ownersOfKind(OwnerTypes, "pointer")),
      BuiltinTypes(Resolve("BuiltinTypes", builtIn("BuiltinTypes"))),
      SynchronousFunctionTypes(Resolve("SynchronousFunctionTypes",
                                       builtIn("SynchronousFunctionTypes"))),
      ElementTypeAliases(
          Resolve("ElementTypeAliases", builtIn("ElementTypeAliases"))),
      KeyTypeAliases(Resolve("KeyTypeAliases", builtIn("KeyTypeAliases"))),
      ConstructionFunctions(wellFormed("ConstructionFunctions", Resolve("ConstructionFunctions",
                                    builtIn("ConstructionFunctions")))),
      EntryUnlinkingMethods(wellFormed("EntryUnlinkingMethods", Resolve("EntryUnlinkingMethods",
                                    builtIn("EntryUnlinkingMethods")))),
      EntryGivingMethods(wellFormed(
          "EntryGivingMethods",
          Resolve("EntryGivingMethods", builtIn("EntryGivingMethods")))),
      EntryAddingMethods(wellFormed(
          "EntryAddingMethods",
          Resolve("EntryAddingMethods", builtIn("EntryAddingMethods")))),
      OwnerAccessMethods(wellFormed(
          "OwnerAccessMethods",
          Resolve("OwnerAccessMethods", builtIn("OwnerAccessMethods")))),
      InPlaceCallees(wellFormed(
          "InPlaceCallees", Resolve("InPlaceCallees", builtIn("InPlaceCallees")))),
      ScopeExitHelpers(
          Resolve("ScopeExitHelpers", builtIn("ScopeExitHelpers"))) {
  for (StringRef Entry : ConstructionFunctions.names()) {
    const auto [Name, Kind] = Entry.split('=');
    CConstructionEntry Parsed;
    Parsed.Qualified = Name.trim();
    Parsed.Kind = Kind.trim();
    if (const auto [Written, Arity] = Parsed.Qualified.rsplit('/');
        !Arity.empty() && llvm::all_of(Arity, llvm::isDigit)) {
      unsigned Count = 0;
      if (!Arity.getAsInteger(10, Count))
        Parsed.Arity = static_cast<int>(Count);
      Parsed.Qualified = Written.trim();
    }
    const auto [Scope, Last] = Parsed.Qualified.rsplit("::");
    Parsed.Last = Last.empty() ? Scope : Last;
    ConstructionEntries.push_back(Parsed);
  }
}

void CVocabulary::forEachList(
    llvm::function_ref<void(StringRef Name, const CNameList &List)> Each)
    const {
  Each("MoveFunctions", MoveFunctions);
  Each("ForwardFunctions", ForwardFunctions);
  Each("ExchangeFunctions", ExchangeFunctions);
  Each("SwapFunctions", SwapFunctions);
  Each("CopyFunctions", CopyFunctions);
  Each("SafeCallees", SafeCallees);
  Each("BlockingCallees", BlockingCallees);
  Each("ViewTypes", ViewTypes);
  Each("RemovingMethods", RemovingMethods);
  Each("FixedArrayTypes", FixedArrayTypes);
  Each("NodeStableContainers", NodeStableContainerEntries);
  Each("OwnerTypes", OwnerTypes);
  Each("BuiltinTypes", BuiltinTypes);
  Each("SynchronousFunctionTypes", SynchronousFunctionTypes);
  Each("ElementTypeAliases", ElementTypeAliases);
  Each("KeyTypeAliases", KeyTypeAliases);
  Each("ConstructionFunctions", ConstructionFunctions);
  Each("EntryUnlinkingMethods", EntryUnlinkingMethods);
  Each("EntryGivingMethods", EntryGivingMethods);
  Each("EntryAddingMethods", EntryAddingMethods);
  Each("OwnerAccessMethods", OwnerAccessMethods);
  Each("InPlaceCallees", InPlaceCallees);
  Each("ScopeExitHelpers", ScopeExitHelpers);
}

const CVocabulary &vocabulary() {
  static const CVocabulary BuiltIn(
      [](StringRef, StringRef BuiltIn) { return BuiltIn.str(); });
  return CurrentVocabulary ? *CurrentVocabulary : BuiltIn;
}

void setVocabulary(std::shared_ptr<const CVocabulary> Vocabulary) {
  CurrentVocabulary = std::move(Vocabulary);
}

bool isMoveFunction(StringRef Name) {
  return vocabulary().MoveFunctions.contains(Name);
}
bool isForwardFunction(StringRef Name) {
  return vocabulary().ForwardFunctions.contains(Name);
}
bool isExchangeFunction(StringRef Name) {
  return vocabulary().ExchangeFunctions.contains(Name);
}
bool isSwapFunction(StringRef Name) {
  return vocabulary().SwapFunctions.contains(Name);
}
bool isCopyFunction(StringRef Name) {
  return vocabulary().CopyFunctions.contains(Name);
}
bool isMoveOrForwardFunction(StringRef Name) {
  return vocabulary().MoveOrForwardFunctions.contains(Name);
}

// The option every check reads that makes the reports attach their fix-its,
// here, not in MalterlibCheck.cpp: the check list's generator
// (add_new_check.py --update-docs) reads a check's base class's source to tell
// whether the check offers fixes, and would mark each check.
bool fixesEnabled(
    const ClangTidyOptions::OptionMap &CheckOptions,
    llvm::function_ref<void(const std::string &Key, const std::string &Message)>
        Invalid) {
  const auto It = CheckOptions.find(FixItsOption);
  if (It == CheckOptions.end())
    return false;
  const StringRef Value = StringRef(It->second.Value).trim();
  long long Number = 0;
  if (std::optional<bool> Parsed = llvm::yaml::parseBool(Value))
    return *Parsed;
  if (!Value.getAsInteger(10, Number))
    return Number != 0;
  Invalid(FixItsOption.str(), (llvm::Twine("invalid configuration value '") +
                               It->second.Value + "' for option '" +
                               FixItsOption + "'; expected a bool")
                                  .str());
  return false;
}

void collectFixesOption(llvm::StringSet<> &Collector) {
  Collector.insert(FixItsOption);
}

void storeFixesOption(const ClangTidyOptions::OptionMap &CheckOptions,
                      ClangTidyOptions::OptionMap &Opts) {
  if (auto It = CheckOptions.find(FixItsOption); It != CheckOptions.end())
    Opts[FixItsOption] = It->second;
}

} // namespace clang::tidy::malterlib
