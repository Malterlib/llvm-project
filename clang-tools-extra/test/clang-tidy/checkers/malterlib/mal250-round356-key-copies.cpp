// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, entries-of finding 1: the pointer form of DMibActorEntriesOf is
// a misuse at the declaration, credited nowhere, on a collection that holds
// copies of entries in its own storage, decided by structure, never by a
// template parameter's name: (1) a template type argument of its class that
// is, by value at the top level, the element type or related to it by
// inheritance is a KEY, unless the class itself declares that what it stores
// is a pointer to it (value_type, mapped_type, element_type); a comparator
// or an allocator that mentions it isn't one; (2) by the one containment
// walk, its fields and bases hold no entry by value. The header's TCMap
// mirrors Malterlib_Container_Map.h (`using CKey = t_CKey; using CValue =
// t_CValue;`, `t_CKey *f_FindSmallestKey()`). Lines marked // W must warn in
// one of the checks, // C must stay clean in both.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CPoolEntry { int m_Client = 0; bool operator < (CPoolEntry const &) const; };
struct CDerivedEntry : CPoolEntry { bool operator < (CDerivedEntry const &) const; };
namespace NR356K
{
	template <typename t_CValue> struct TCLinkedList { t_CValue &f_InsertLast(); t_CValue *f_GetFirst(); };
	template <class K, class V> struct TCMyMap { K *f_FirstKey(); V const *f_Find(K const &) const; };
	template <class T> struct TCIdx { using value_type = T *; T *f_Front() const; T *m_pSlot = nullptr; };
	template <class T> struct TCIdxSpare { using value_type = T *; T *f_Front() const; T *m_pSlot = nullptr; T m_Spare; };
	template <class T> struct TCLess { bool operator () (T const &, T const &) const; };
	template <class T, class t_CCompare> struct TCSorted { using value_type = T; T const &f_Get(int) const; };
}
struct CActorK : CDistributedAppActor
{
	TCFuture<int> f_Key()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pKey = mp_ByKey.f_FindSmallestKey();
		co_await fg_Connect();
		co_return pKey->m_Client; // W (not reported by 7621b778fe18): a key of an entry-keyed map isn't credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pKey' refers into the data of the actor and is used after a suspension, during which other calls of the actor{{.*}}
	}
	TCFuture<int> f_MyKey()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pKey = mp_ByMyKey.f_FirstKey();
		co_await fg_Connect();
		co_return pKey->m_Client; // W: a key of an entry-keyed map of other parameter names isn't credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pKey' refers into the data of the actor and is used after a suspension, during which other calls of the actor{{.*}}
	}
	TCFuture<int> f_Int()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		auto const &rMap = mp_ByInt;
		CPoolEntry *p = *rMap.f_FindEqual(1);
		co_await fg_Connect();
		co_return p->m_Client; // C: a map keyed by a number, its value credited
	}
	TCFuture<int> f_Name()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		auto const &rMap = mp_ByName;
		CPoolEntry *p = *rMap.f_FindEqual(NMib::NStr::CStr("a"));
		co_await fg_Connect();
		co_return p->m_Client; // C: a map keyed by a string, its value credited
	}
	TCFuture<int> f_Idx()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *p = mp_Idx.f_Front();
		co_await fg_Connect();
		co_return p->m_Client; // C: a class of the element type that declares it stores pointers, credited
	}
	TCFuture<int> f_IdxSpare()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *p = mp_IdxSpare.f_Front();
		co_await fg_Connect();
		co_return p->m_Client; // W (not reported by 7621b778fe18): the same keeping an entry by value too, not credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Sorted()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *p = mp_Sorted.f_Get(0);
		co_await fg_Connect();
		co_return p->m_Client; // C: pointers sorted by a comparator that mentions the entry, credited
	}
	DMibActorEntries(Destroy) NR356K::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCMap<CPoolEntry, CPoolEntry *> mp_ByKey; // W (not reported by 7621b778fe18): keyed by the entry type
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:62: warning: 'mp_ByKey' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an el{{.*}}
	DMibActorEntriesOf(mp_Pool) NR356K::TCMyMap<CPoolEntry, CPoolEntry *> mp_ByMyKey; // W: keyed by the entry type, other parameter names
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:72: warning: 'mp_ByMyKey' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive collection, but its{{.*}}
	DMibActorEntriesOf(mp_Pool) TCMap<CDerivedEntry, CPoolEntry *> mp_ByDerived; // W (not reported by 7621b778fe18): keyed by a class derived from it
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:65: warning: 'mp_ByDerived' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to a{{.*}}
	DMibActorEntriesOf(mp_Pool) TCMap<int, CPoolEntry *> mp_ByInt; // C: keyed by a number
	DMibActorEntriesOf(mp_Pool) TCMap<NMib::NStr::CStr, CPoolEntry *> mp_ByName; // C: keyed by a string
	DMibActorEntriesOf(mp_Pool) TCMap<CPoolEntry *, CPoolEntry *> mp_ByPointer; // C: keyed by a pointer to an entry
	DMibActorEntriesOf(mp_Pool) NR356K::TCIdx<CPoolEntry> mp_Idx; // C: declares value_type = T *, holds only pointers
	DMibActorEntriesOf(mp_Pool) NR356K::TCIdxSpare<CPoolEntry> mp_IdxSpare; // W (not reported by 7621b778fe18): declares value_type = T *, but keeps a T m_Spare
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: 'mp_IdxSpare' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an{{.*}}
	DMibActorEntriesOf(mp_Pool) NR356K::TCSorted<CPoolEntry *, NR356K::TCLess<CPoolEntry>> mp_Sorted; // C: a comparator that mentions the entry
};
