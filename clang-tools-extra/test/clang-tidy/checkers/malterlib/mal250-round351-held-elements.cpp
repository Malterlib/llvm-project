// RUN: %check_clang_tidy -check-suffix=CREDIT -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, entries-of finding 1: the one "can't give anything back" test
// of an argument counts what it holds by containment (section E): by-value
// members, bases, array elements and the elements and keys of every declared
// owner in it, at any depth; any of them related to the element type by
// inheritance either way can be given back, so the call proves no entry, in
// the credit and list B alike, also of Member's own accessor; an owner of
// unrelated plain data stays a key (lines marked // W must warn in one of the
// checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
struct CDerivedEntry : CEntry {};
struct CWrap { TCMap<int, CEntry> m_Map; };
template <typename T> struct TCIndex
{
	using value_type = T;
	T &operator [] (int);
	T const &operator [] (int) const;
	void f_Insert(T const &);
	T f_FindInMap(TCMap<int, CEntry> const &_Keys) const;
	T f_FindInWrap(CWrap const &_Keys) const;
	T f_FindInNested(TCMap<int, TCLinkedList<CEntry>> const &_Keys) const;
	T f_FindInDerived(TCMap<int, CDerivedEntry> const &_Keys) const;
	T f_FindInNumbers(TCMap<int, int> const &_Keys) const;
	T f_FindByName(NMib::NStr::CStr const &_Name) const;
};
template <typename T> struct TCPool
{
	using value_type = T;
	T &operator [] (int);
	T *f_FindAny(TCMap<int, CEntry> const &_Keys) { return fg_ModelResult<T *>(*this); }
	T *f_FindByName(NMib::NStr::CStr const &_Name) { return fg_ModelResult<T *>(*this); }
};
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Map()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindInMap(mp_OtherMap);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 81043598c645): may be an element of mp_OtherMap
// CHECK-MESSAGES-CREDIT: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Wrap()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindInWrap(mp_Wrap);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 81043598c645): a struct wrapping the map
// CHECK-MESSAGES-CREDIT: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Nested()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindInNested(mp_Nested);
		co_await fg_Suspend();
		co_return p->m_Value; // W an owner nested in an owner
// CHECK-MESSAGES-CREDIT: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Derived()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindInDerived(mp_DerivedMap);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 81043598c645): elements of a derived class
// CHECK-MESSAGES-CREDIT: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Numbers()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindInNumbers(mp_Numbers);
		co_await fg_Suspend();
		co_return p->m_Value; // C unrelated plain data, a key
	}
	TCFuture<int> f_Name()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindByName("Name");
		co_await fg_Suspend();
		co_return p->m_Value; // C a string key
	}
	void f_Verify()
	{
		m_pCur = mp_Index.f_FindInMap(mp_OtherMap); // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		mp_Index.f_Insert(mp_Index.f_FindInNested(mp_Nested)); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:21: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not{{.*}}
		m_pCur = mp_Index.f_FindByName("Name"); // C a string key
	}
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
	TCMap<int, CEntry> mp_OtherMap;
	TCMap<int, TCLinkedList<CEntry>> mp_Nested;
	TCMap<int, CDerivedEntry> mp_DerivedMap;
	TCMap<int, int> mp_Numbers;
	CWrap mp_Wrap;
};
struct CAppOwnAccessor : CDistributedAppActor
{
	void f_Verify(TCMap<int, CEntry> const &_Other)
	{
		m_pCur = mp_Pool.f_FindAny(_Other); // W (not reported by 81043598c645): Member's own accessor
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		m_pCur = mp_Pool.f_FindByName("Name"); // C a string key
	}
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
};
