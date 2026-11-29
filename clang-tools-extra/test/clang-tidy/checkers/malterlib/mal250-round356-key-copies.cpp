// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, entries-of finding 1: the pointer form of DMibActorEntriesOf is
// a misuse at the declaration on a collection any of whose KEY types (every
// template type argument but the pointers to entries) is the element type
// or related to it by inheritance: such a collection holds copies of
// entries in its own storage, and is credited nowhere. The keys of the
// header's TCMap are found as in Malterlib_Container_Map.h (`using CKey =
// t_CKey; using CValue = t_CValue;`, `t_CKey *f_FindSmallestKey()`). Lines
// marked // W must warn in one of the checks, // C must stay clean in both.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CPoolEntry { int m_Client = 0; bool operator < (CPoolEntry const &) const; };
struct CDerivedEntry : CPoolEntry { bool operator < (CDerivedEntry const &) const; };
namespace NR356K { template <typename t_CValue> struct TCLinkedList { t_CValue &f_InsertLast(); t_CValue *f_GetFirst(); }; }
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
	DMibActorEntries(Destroy) NR356K::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCMap<CPoolEntry, CPoolEntry *> mp_ByKey; // W (not reported by 7621b778fe18): keyed by the entry type
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:62: warning: 'mp_ByKey' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an el{{.*}}
	DMibActorEntriesOf(mp_Pool) TCMap<CDerivedEntry, CPoolEntry *> mp_ByDerived; // W (not reported by 7621b778fe18): keyed by a class derived from it
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:65: warning: 'mp_ByDerived' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to a{{.*}}
	DMibActorEntriesOf(mp_Pool) TCMap<int, CPoolEntry *> mp_ByInt; // C: keyed by a number
	DMibActorEntriesOf(mp_Pool) TCMap<NMib::NStr::CStr, CPoolEntry *> mp_ByName; // C: keyed by a string
	DMibActorEntriesOf(mp_Pool) TCMap<CPoolEntry *, CPoolEntry *> mp_ByPointer; // C: keyed by a pointer to an entry
};
