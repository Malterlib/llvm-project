// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: types}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The type summary (SOLVER.md §10): its record of each type, on the shapes
// the older predicates got wrong in review; the queries of two types, of a
// path of classes, of an owner's members, of a collection and its element.
#include "malterlib-concurrency.h"

namespace NMib::NContainer {
template <typename t_CValue> struct TCVector {
  t_CValue *m_pData;
  int m_Size;
  t_CValue &operator[](int _Index);
  t_CValue const &operator[](int _Index) const;
};
template <typename t_CKey, typename t_CValue> struct TCMap {
  struct CIterator {
    t_CValue &operator*() const;
    t_CValue *operator->() const;
  };
  CIterator begin() const;
  CIterator end() const;
  CIterator f_Find(t_CKey const &_Key) const;
  t_CValue *f_FindValue(t_CKey const &_Key) const;
  t_CKey const &f_GetKey(CIterator const &_Iterator) const;
  t_CValue &f_Insert(t_CKey const &_Key, t_CValue const &_Value);
  void *m_pRoot;
};
} // namespace NMib::NContainer
using NMib::NContainer::TCMap;
using NMib::NContainer::TCVector;

template <typename t_CType> struct TestType;
// A variable of a specialization makes clang instantiate it; the summary
// reads only what clang has made.
template <typename t_CHolder, typename t_CHeld> struct TestHold;
template <typename t_CDerived, typename t_CBase> struct TestPath;
template <typename t_COwner> struct TestAccessors;
template <typename t_CCollection, typename t_CElement> struct TestCopies;

// A class that keeps a T in bytes: it answers for its template argument.
template <typename t_CType> struct TCOptional {
  alignas(t_CType) unsigned char m_Bytes[sizeof(t_CType)];
  bool m_bValid;
};
using TestType_OptionalNumber = TCOptional<int>;
inline auto g_OptionalNumber = sizeof(TestType_OptionalNumber);
// CHECK-LABEL: {{^}}type OptionalNumber = TCOptional<int>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: _Bool; int; unsigned char; unsigned char[4];{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_OptionalPointer = TCOptional<int *>;
inline auto g_OptionalPointer = sizeof(TestType_OptionalPointer);
// CHECK-LABEL: {{^}}type OptionalPointer = TCOptional<int *>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: _Bool; int *; unsigned char; unsigned char[8];{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (a pointer or reference not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// A template template argument: refused.
template <template <typename> class t_CTemplate> struct TCUses {
  t_CTemplate<int> m_Value;
};
using TestType_TemplateTemplate = TCUses<TCOptional>;
inline auto g_TemplateTemplate = sizeof(TestType_TemplateTemplate);
// CHECK-LABEL: {{^}}type TemplateTemplate = TCUses<TCOptional>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: refused: a template template argument, or a class in a lambda{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (a template template argument, or a class in a lambda){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// An owner nested in an owner: by the element types, at any depth.
using TestType_NestedOwnerOfNumbers = TCVector<TCVector<int>>;
inline auto g_NestedOwnerOfNumbers =
    sizeof(TestType_NestedOwnerOfNumbers) + sizeof(TCVector<int>);
// CHECK-LABEL: {{^}}type NestedOwnerOfNumbers = TCVector<TCVector<int>>{{$}}
// CHECK-NEXT: kinds: class owner stable-owner{{$}}
// CHECK-NEXT: holds: int; struct NMib::NContainer::TCVector<int>;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_NestedOwnerOfPointers = TCVector<TCVector<int *>>;
inline auto g_NestedOwnerOfPointers =
    sizeof(TestType_NestedOwnerOfPointers) + sizeof(TCVector<int *>);
// CHECK-LABEL: {{^}}type NestedOwnerOfPointers = TCVector<TCVector<int *>>{{$}}
// CHECK-NEXT: kinds: class owner stable-owner{{$}}
// CHECK-NEXT: holds: int *; struct NMib::NContainer::TCVector<int *>;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// A key that derives from the entry, and one that holds an entry.
struct CEntry {
  int m_Value;
};
struct CDerivedKey : CEntry {};
struct CHoldsEntry {
  CEntry *m_pEntry;
};
struct CPlainKey {
  int m_Value;
};
using TestHold_DerivedKey = TestHold<CDerivedKey, CEntry>;
// CHECK-LABEL: {{^}}hold DerivedKey: can-hold yes; related yes; can-give-back yes{{$}}
using TestHold_HoldsEntry = TestHold<CHoldsEntry, CEntry>;
// CHECK-LABEL: {{^}}hold HoldsEntry: can-hold yes; related no; can-give-back yes{{$}}
using TestHold_PlainKey = TestHold<CPlainKey, CEntry>;
// CHECK-LABEL: {{^}}hold PlainKey: can-hold no; related no; can-give-back no{{$}}
using TestHold_VectorOfEntries = TestHold<TCVector<CEntry>, CEntry>;
// CHECK-LABEL: {{^}}hold VectorOfEntries: can-hold yes; related no; can-give-back yes{{$}}

// A function pointer as a virtual function's result; an annotated pointer
// inside a class a virtual function gives by value.
struct CGivesFunction {
  virtual void (*f_Get() const)();
  int m_Value;
};
struct CStaticResult {
  DMibStaticStorage int const *m_pValue;
};
struct CGivesStaticResult {
  virtual CStaticResult f_Get() const;
};
struct CNonStaticResult {
  int const *m_pValue;
};
struct CGivesNonStaticResult {
  virtual CNonStaticResult f_Get() const;
};
using TestType_GivesFunction = CGivesFunction;
// CHECK-LABEL: {{^}}type GivesFunction = CGivesFunction{{$}}
// CHECK-NEXT: kinds: class polymorphic{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment implicit/memberwise; move-assignment implicit/memberwise;{{$}}
using TestType_StaticResult = CStaticResult;
inline auto g_StaticResult = sizeof(TestType_StaticResult);
// CHECK-LABEL: {{^}}type StaticResult = CStaticResult{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: const int *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_GivesStaticResult = CGivesStaticResult;
// CHECK-LABEL: {{^}}type GivesStaticResult = CGivesStaticResult{{$}}
// CHECK-NEXT: kinds: class polymorphic{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment implicit/memberwise; move-assignment implicit/memberwise;{{$}}
using TestType_GivesNonStaticResult = CGivesNonStaticResult;
// CHECK-LABEL: {{^}}type GivesNonStaticResult = CGivesNonStaticResult{{$}}
// CHECK-NEXT: kinds: class polymorphic{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (CGivesNonStaticResult::f_Get: a virtual function whose result can refer to what isn't static){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment implicit/memberwise; move-assignment implicit/memberwise;{{$}}

// A link with a virtual function, as a base and as a member; a C-variadic
// virtual function; an owning pointer of a number.
struct DMibIntrusiveLink CLink {
  virtual CLink *f_Next() const;
  CLink *m_pNext;
};
struct CViaLink : CLink {
  int m_Value;
};
struct CHoldsLink {
  CLink m_Link;
  int m_Value;
};
struct CVariadic {
  virtual void f_Get(...) const;
};
namespace NMib::NStorage {
template <typename t_CType> struct TCUniquePointer {
  t_CType *m_pValue;
  t_CType *operator->() const;
};
} // namespace NMib::NStorage
using TestType_ViaLink = CViaLink;
// CHECK-LABEL: {{^}}type ViaLink = CViaLink{{$}}
// CHECK-NEXT: kinds: class polymorphic{{$}}
// CHECK-NEXT: holds: int; struct CLink; struct CLink *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (CLink::f_Next: a virtual function whose result can refer to what isn't static){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment implicit/memberwise; move-assignment implicit/memberwise;{{$}}
using TestType_HoldsLink = CHoldsLink;
// CHECK-LABEL: {{^}}type HoldsLink = CHoldsLink{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; struct CLink; struct CLink *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (CLink::f_Next: a virtual function whose result can refer to what isn't static){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment not-declared/memberwise; move-assignment not-declared/memberwise;{{$}}
using TestType_Variadic = CVariadic;
// CHECK-LABEL: {{^}}type Variadic = CVariadic{{$}}
// CHECK-NEXT: kinds: class polymorphic{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (CVariadic::f_Get: a virtual function that is C variadic){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/memberwise; copy-assignment implicit/memberwise; move-assignment implicit/memberwise;{{$}}
using TestType_UniqueNumber = NMib::NStorage::TCUniquePointer<int>;
inline auto g_UniqueNumber = sizeof(TestType_UniqueNumber);
// CHECK-LABEL: {{^}}type UniqueNumber = NMib::NStorage::TCUniquePointer<int>{{$}}
// CHECK-NEXT: kinds: class owner{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// An incomplete class: refused.
struct CIncomplete;
using TestType_Incomplete = CIncomplete;
// CHECK-LABEL: {{^}}type Incomplete = CIncomplete{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: refused: an incomplete class{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an incomplete class){{$}}

// A class local to a lambda: refused.
inline auto g_Lambda = [] {
  struct CLocal {
    int *m_pValue;
  };
  return CLocal{};
};
using TestType_LocalToLambda = decltype(g_Lambda());
// CHECK-LABEL: {{^}}type LocalToLambda = decltype(g_Lambda()){{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: refused: a template template argument, or a class in a lambda{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (a template template argument, or a class in a lambda){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// Replaceability, by what clang computed for each class of a path.
struct CNoOperations {
  CNoOperations(CNoOperations const &) = delete;
  CNoOperations &operator=(CNoOperations const &) = delete;
};
struct CDerivedNoOperations : CNoOperations {};
struct CNotYetDeclared {
  int m_Value;
};
struct CUserWritten {
  CUserWritten(CUserWritten &&);
  CUserWritten &operator=(CUserWritten &&) = delete;
};
struct CChangesSource {
  CChangesSource(CChangesSource &);
  CChangesSource &operator=(CChangesSource const &) = delete;
};
struct CDerivedOfUserWritten : CUserWritten {
  CDerivedOfUserWritten(CDerivedOfUserWritten const &) = delete;
  CDerivedOfUserWritten &operator=(CDerivedOfUserWritten const &) = delete;
};
using TestType_NoOperations = CNoOperations;
// CHECK-LABEL: {{^}}type NoOperations = CNoOperations{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: yes{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor not-declared/deleted; copy-assignment deleted/deleted; move-assignment not-declared/deleted;{{$}}
using TestType_NotYetDeclared = CNotYetDeclared;
inline auto g_NotYetDeclared = sizeof(TestType_NotYetDeclared);
// CHECK-LABEL: {{^}}type NotYetDeclared = CNotYetDeclared{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_UserWritten = CUserWritten;
// CHECK-LABEL: {{^}}type UserWritten = CUserWritten{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor undefined/opaque; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
using TestType_ChangesSource = CChangesSource;
// CHECK-LABEL: {{^}}type ChangesSource = CChangesSource{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor undefined/opaque; move-constructor not-declared/stops; copy-assignment deleted/deleted; move-assignment not-declared/deleted;{{$}}
using TestPath_NoOperations = TestPath<CDerivedNoOperations, CNoOperations>;
// CHECK-LABEL: {{^}}path NoOperations: not-replaceable yes{{$}}
using TestPath_BaseReplaceable = TestPath<CDerivedOfUserWritten, CUserWritten>;
// CHECK-LABEL: {{^}}path BaseReplaceable: not-replaceable no{{$}}

// The memberwise operations clang selects, one declared and not defined.
struct CDeclaredOnly {
  CDeclaredOnly(CDeclaredOnly const &);
  CDeclaredOnly(CDeclaredOnly &&);
  CDeclaredOnly &operator=(CDeclaredOnly const &);
};
struct CHoldsDeclaredOnly {
  CDeclaredOnly m_Member;
};
struct CHoldsConst {
  TCVector<int> const m_Member;
};
struct CHoldsVector {
  TCVector<int> m_Member;
  CHoldsVector(CHoldsVector const &) = default;
  CHoldsVector(CHoldsVector &&) = default;
};
using TestType_DeclaredOnly = CDeclaredOnly;
// CHECK-LABEL: {{^}}type DeclaredOnly = CDeclaredOnly{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor undefined/opaque; move-constructor undefined/opaque; copy-assignment undefined/opaque; move-assignment not-declared/stops;{{$}}
using TestType_HoldsDeclaredOnly = CHoldsDeclaredOnly;
// CHECK-LABEL: {{^}}type HoldsDeclaredOnly = CHoldsDeclaredOnly{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: struct CDeclaredOnly;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor implicit/stops; move-constructor implicit/stops; copy-assignment implicit/stops; move-assignment implicit/stops;{{$}}
using TestType_HoldsConst = CHoldsConst;
// CHECK-LABEL: {{^}}type HoldsConst = CHoldsConst{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; struct NMib::NContainer::TCVector<int>;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor implicit/memberwise; move-constructor implicit/stops; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
using TestType_HoldsVector = CHoldsVector;
// CHECK-LABEL: {{^}}type HoldsVector = CHoldsVector{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; struct NMib::NContainer::TCVector<int>;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor defaulted/trivial; move-constructor defaulted/trivial; copy-assignment deleted/deleted; move-assignment not-declared/deleted;{{$}}

// Handles by their structure, and an owner whose begin and end give them.
struct CHandle {
  int &operator*() const;
};
using TestType_Handle = CHandle;
inline auto g_Handle = sizeof(TestType_Handle);
// CHECK-LABEL: {{^}}type Handle = CHandle{{$}}
// CHECK-NEXT: kinds: class handle{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_MapIterator = TCMap<int, int>::CIterator;
inline auto g_MapIterator = sizeof(TestType_MapIterator);
// CHECK-LABEL: {{^}}type MapIterator = TCMap<int, int>::CIterator{{$}}
// CHECK-NEXT: kinds: class handle{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestAccessors_Map = TestAccessors<TCMap<int, CEntry>>;
inline auto g_Map = sizeof(TCMap<int, CEntry>);
inline auto g_EntryMapIterator = sizeof(TCMap<int, CEntry>::CIterator);
// CHECK-LABEL: {{^}}accessors Map{{$}}
// CHECK-NEXT: iterator CIterator: yes{{$}}
// CHECK-NEXT: begin: iterating{{$}}
// CHECK-NEXT: end: iterating{{$}}
// CHECK-NEXT: f_Find: element{{$}}
// CHECK-NEXT: f_FindValue: element{{$}}
// CHECK-NEXT: f_GetKey: none{{$}}
// CHECK-NEXT: f_Insert: none{{$}}

// A collection keyed by its own element type, the exception decided on the
// template as written.
template <typename t_CValue> struct TCPointers {
  using value_type = t_CValue *;
  void f_Add(t_CValue *_pValue);
};
template <typename t_CKey, typename t_CValue> struct TCKeyed {
  using value_type = t_CValue *;
  void f_Add(t_CKey const &_Key, t_CValue *_pValue);
};
template <typename t_CValue> struct TCHoldsValues {
  t_CValue m_Values[4];
  t_CValue *const &f_Slot() const;
  t_CValue *&f_Changeable() const;
};
using TestCopies_Exempt = TestCopies<TCPointers<CEntry>, CEntry>;
// CHECK-LABEL: {{^}}copies Exempt: valid yes; keys; holds-by-value no; const-slot no{{$}}
using TestCopies_Keyed = TestCopies<TCKeyed<CEntry, CEntry>, CEntry>;
// CHECK-LABEL: {{^}}copies Keyed: valid yes; keys CEntry; holds-by-value no; const-slot no{{$}}
using TestCopies_ByValue = TestCopies<TCHoldsValues<CEntry>, CEntry>;
inline auto g_Copies = sizeof(TCPointers<CEntry>) + sizeof(TCKeyed<CEntry, CEntry>) +
// CHECK-LABEL: {{^}}copies ByValue: valid yes; keys CEntry; holds-by-value yes; const-slot yes{{$}}
                       sizeof(TCHoldsValues<CEntry>);

// Recursive and mutually recursive types: one answer for the group.
struct CTree {
  TCVector<CTree> m_Children;
  int m_Value;
};
struct CLeft;
struct CRight {
  CLeft *m_pLeft;
};
struct CLeft {
  CRight m_Right;
};
struct CConvertsLeft;
struct CConvertsRight {
  operator CConvertsLeft() const;
};
struct CConvertsLeft {
  operator CConvertsRight() const;
  int m_Value;
};
using TestType_Tree = CTree;
inline auto g_Tree = sizeof(TestType_Tree);
// CHECK-LABEL: {{^}}type Tree = CTree{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; struct CTree; struct NMib::NContainer::TCVector<struct CTree>;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_Left = CLeft;
inline auto g_Left = sizeof(TestType_Left);
// CHECK-LABEL: {{^}}type Left = CLeft{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: struct CLeft *; struct CRight;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CRight::m_pLeft: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_ConvertsLeft = CConvertsLeft;
inline auto g_ConvertsLeft = sizeof(TestType_ConvertsLeft);
// CHECK-LABEL: {{^}}type ConvertsLeft = CConvertsLeft{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// `void` as a template argument holds nothing: the class is judged by its
// other facts. A function type as one is refused (a type-erased callable).
template <typename t_CResult> struct TCResultOf {
  int m_State;
};
using TestType_ResultOfVoid = TCResultOf<void>;
inline auto g_ResultOfVoid = sizeof(TestType_ResultOfVoid);
// CHECK-LABEL: {{^}}type ResultOfVoid = TCResultOf<void>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; void;{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
using TestType_ResultOfSignature = TCResultOf<void(int)>;
inline auto g_ResultOfSignature = sizeof(TestType_ResultOfSignature);
// CHECK-LABEL: {{^}}type ResultOfSignature = TCResultOf<void (int)>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; void (int);{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}

// The first review of the type summary (T1 to T5).
// T1: a shared or weak pointer refers to what others hold too.
using TestType_SharedPointer = NMib::NStorage::TCSharedPointer<int>;
inline auto g_SharedPointer = sizeof(TestType_SharedPointer);
// CHECK-LABEL: {{^}}type SharedPointer = NMib::NStorage::TCSharedPointer<int>{{$}}
// CHECK-NEXT: kinds: class owner{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/memberwise; move-constructor not-declared/stops; copy-assignment not-declared/memberwise; move-assignment not-declared/stops;{{$}}
using TestType_WeakPointer = NMib::NStorage::TCWeakPointer<int>;
inline auto g_WeakPointer = sizeof(TestType_WeakPointer);
// CHECK-LABEL: {{^}}type WeakPointer = NMib::NStorage::TCWeakPointer<int>{{$}}
// CHECK-NEXT: kinds: class owner{{$}}
// CHECK-NEXT: holds: int;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
// T2: a conversion function template converts to any function pointer.
struct CConvertsToAnything {
  template <typename t_CTo> operator t_CTo() const;
};
using TestType_ConvertsToAnything = CConvertsToAnything;
// CHECK-LABEL: {{^}}type ConvertsToAnything = CConvertsToAnything{{$}}
// CHECK-NEXT: kinds: class callable{{$}}
// CHECK-NEXT: holds:{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
// T3: an operation with a visible body is judged in it; one without, or a
// base's assignment brought in by `using`, replaces.
struct CForwardsUndefined {
  CForwardsUndefined(CForwardsUndefined const &) = delete;
  CForwardsUndefined(CForwardsUndefined &&) = delete;
  CForwardsUndefined &operator=(CForwardsUndefined const &) = delete;
  CForwardsUndefined &operator=(CForwardsUndefined &&) = delete;
  template <typename t_CSource> CForwardsUndefined(t_CSource &&);
  int *m_p;
};
using TestType_ForwardsUndefined = CForwardsUndefined;
// CHECK-LABEL: {{^}}type ForwardsUndefined = CForwardsUndefined{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CForwardsUndefined::m_p: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor deleted/deleted; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
struct CForwardsDefined {
  CForwardsDefined(CForwardsDefined const &) = delete;
  CForwardsDefined(CForwardsDefined &&) = delete;
  CForwardsDefined &operator=(CForwardsDefined const &) = delete;
  CForwardsDefined &operator=(CForwardsDefined &&) = delete;
  template <typename t_CSource> CForwardsDefined(t_CSource &&) {}
  int *m_p;
};
using TestType_ForwardsDefined = CForwardsDefined;
// CHECK-LABEL: {{^}}type ForwardsDefined = CForwardsDefined{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CForwardsDefined::m_p: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: yes{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor deleted/deleted; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
struct CAssignsPointerUndefined {
  CAssignsPointerUndefined(CAssignsPointerUndefined const &) = delete;
  CAssignsPointerUndefined(CAssignsPointerUndefined &&) = delete;
  CAssignsPointerUndefined &operator=(CAssignsPointerUndefined const &) = delete;
  CAssignsPointerUndefined &operator=(CAssignsPointerUndefined &&) = delete;
  CAssignsPointerUndefined &operator=(int *);
  int *m_p;
};
using TestType_AssignsPointerUndefined = CAssignsPointerUndefined;
// CHECK-LABEL: {{^}}type AssignsPointerUndefined = CAssignsPointerUndefined{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CAssignsPointerUndefined::m_p: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor deleted/deleted; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
struct CAssignsPointerDefined {
  CAssignsPointerDefined(CAssignsPointerDefined const &) = delete;
  CAssignsPointerDefined(CAssignsPointerDefined &&) = delete;
  CAssignsPointerDefined &operator=(CAssignsPointerDefined const &) = delete;
  CAssignsPointerDefined &operator=(CAssignsPointerDefined &&) = delete;
  CAssignsPointerDefined &operator=(int *_p) {
    m_p = _p;
    return *this;
  }
  int *m_p;
};
using TestType_AssignsPointerDefined = CAssignsPointerDefined;
// CHECK-LABEL: {{^}}type AssignsPointerDefined = CAssignsPointerDefined{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CAssignsPointerDefined::m_p: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: yes{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor deleted/deleted; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
struct CAssignedBase {
  int *m_p;
};
struct CUsesBaseAssignment : CAssignedBase {
  using CAssignedBase::operator=;
  CUsesBaseAssignment(CUsesBaseAssignment const &) = delete;
  CUsesBaseAssignment(CUsesBaseAssignment &&) = delete;
  CUsesBaseAssignment &operator=(CUsesBaseAssignment const &) = delete;
  CUsesBaseAssignment &operator=(CUsesBaseAssignment &&) = delete;
};
using TestType_UsesBaseAssignment = CUsesBaseAssignment;
// CHECK-LABEL: {{^}}type UsesBaseAssignment = CUsesBaseAssignment{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int *; struct CAssignedBase;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (CAssignedBase::m_p: a pointer or reference member not declared DMibStaticStorage){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor deleted/deleted; move-constructor deleted/deleted; copy-assignment deleted/deleted; move-assignment deleted/deleted;{{$}}
// T4: a pointer to a polymorphic class that isn't final can hold anything.
struct CPolymorphic {
  virtual ~CPolymorphic();
};
using TestHold_PolymorphicHoldsNumber = TestHold<CPolymorphic *, int>;
// CHECK-LABEL: {{^}}hold PolymorphicHoldsNumber: can-hold yes; related no; can-give-back yes{{$}}
// T5: an owner known by name is an owner, also before clang instantiates it.
struct CNeverInstantiated;
using TestType_UninstantiatedOwner = TCVector<CNeverInstantiated>;
// CHECK-LABEL: {{^}}type UninstantiatedOwner = TCVector<CNeverInstantiated>{{$}}
// CHECK-NEXT: kinds: class owner stable-owner{{$}}
// CHECK-NEXT: holds: struct CNeverInstantiated;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: yes{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// A class with `operator*` or `operator->` is a handle, also one that keeps
// what they give in its own bytes (CONTRACTS.md §1.C.6: nothing says what
// bytes hold); a value holder only when every overload is declared
// `DMibReturnsPart()`.
template <typename t_CType> struct TCHoldsInPlace {
  alignas(t_CType) unsigned char m_Bytes[sizeof(t_CType)];
  t_CType &operator*();
  t_CType *operator->();
};
using TestType_HoldsInPlace = TCHoldsInPlace<int>;
inline auto g_HoldsInPlace = sizeof(TestType_HoldsInPlace);
// CHECK-LABEL: {{^}}type HoldsInPlace = TCHoldsInPlace<int>{{$}}
// CHECK-NEXT: kinds: class handle{{$}}
// CHECK-NEXT: holds: int; unsigned char; unsigned char[4];{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
template <typename t_CType> struct TCPointsElsewhere {
  void *m_pObject;
  t_CType &operator*();
};
using TestType_PointsElsewhere = TCPointsElsewhere<int>;
inline auto g_PointsElsewhere = sizeof(TestType_PointsElsewhere);
// CHECK-LABEL: {{^}}type PointsElsewhere = TCPointsElsewhere<int>{{$}}
// CHECK-NEXT: kinds: class handle{{$}}
// CHECK-NEXT: holds: int; void *;{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
template <typename t_CType> struct TCDeclaredHolder {
  alignas(t_CType) unsigned char m_Bytes[sizeof(t_CType)];
  DMibReturnsPart() t_CType &operator*();
  DMibReturnsPart() t_CType const &operator*() const;
  DMibReturnsPart() t_CType *operator->();
};
using TestType_DeclaredHolder = TCDeclaredHolder<int>;
inline auto g_DeclaredHolder = sizeof(TestType_DeclaredHolder);
// CHECK-LABEL: {{^}}type DeclaredHolder = TCDeclaredHolder<int>{{$}}
// CHECK-NEXT: kinds: class{{$}}
// CHECK-NEXT: holds: int; unsigned char; unsigned char[4];{{$}}
// CHECK-NEXT: plain-data: yes{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: no{{$}}
// CHECK-NEXT: deeply-static: yes{{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
template <typename t_CType> struct TCHalfDeclared {
  alignas(t_CType) unsigned char m_Bytes[sizeof(t_CType)];
  DMibReturnsPart() t_CType &operator*();
  t_CType *operator->();
};
using TestType_HalfDeclared = TCHalfDeclared<int>;
inline auto g_HalfDeclared = sizeof(TestType_HalfDeclared);
// CHECK-LABEL: {{^}}type HalfDeclared = TCHalfDeclared<int>{{$}}
// CHECK-NEXT: kinds: class handle{{$}}
// CHECK-NEXT: holds: int; unsigned char; unsigned char[4];{{$}}
// CHECK-NEXT: plain-data: no{{$}}
// CHECK-NEXT: holds-callable: no{{$}}
// CHECK-NEXT: can-refer: yes{{$}}
// CHECK-NEXT: deeply-static: no (an owner, a view or an iterator){{$}}
// CHECK-NEXT: not-replaceable: no{{$}}
// CHECK-NEXT: operations: copy-constructor not-declared/trivial; move-constructor not-declared/trivial; copy-assignment not-declared/trivial; move-assignment not-declared/trivial;{{$}}
