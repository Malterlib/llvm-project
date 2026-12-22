// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 340, entries-of findings 1-3: "before it has its value" lives inside
// the construction of an object path, also the path a function annotated
// with Member stands for; what Member itself gives is an entry only when it
// IS an element (accessor, iterator dereference, range-for element alike);
// the "can't give anything back" test takes the argument's own type too
// (lines marked // W must warn in one of the two checks, // C must stay
// clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
struct CKey { int m_Key = 0; };
struct CDerivedKey : CKey { CEntry *m_pHidden = &g_Foreign; };
namespace NB
{
	template <typename T> struct TCPool
	{
		struct CIterator
		{
			T &operator * () const;
			CIterator &operator ++ ();
			bool operator != (CIterator const &) const;
		};
		struct CSlotIterator
		{
			T *&operator * () const;
			CSlotIterator &operator ++ ();
			bool operator != (CSlotIterator const &) const;
		};
		TCPool();
		T &f_InsertLast();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		T *&f_Slot() { return fg_ModelResult<T *&>(*this); }
		T *const &f_Slot() const;
		CIterator f_Iterate() { return fg_ModelResult<CIterator>(*this); }
		CIterator f_Iterate() const;
		CSlotIterator f_IterateSlots() { return fg_ModelResult<CSlotIterator>(*this); }
		CSlotIterator f_IterateSlots() const;
		CSlotIterator begin();
		CSlotIterator begin() const;
		CSlotIterator end();
		CSlotIterator end() const;
		T *f_Find(CKey const &_Key) { return fg_ModelResult<T *>(*this); }
		T const *f_Find(CKey const &_Key) const;
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		TCFree(T *_pFirst);
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
	};
}
struct CLater : CPhaseActor
{
	CLater() : m_pInit(fp_First()), mp_Made(fp_First()) {} // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:21: warning: 'm_pInit' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:34: warning: 'mp_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry *fp_First();
	DMibActorEntriesOf(mp_Pool) CEntry &fp_FirstReference();
	DMibActorEntriesOf(mp_Pool) CEntry *m_pInit = nullptr;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Made;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEarly = fp_First(); // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: 'm_pEarly' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is{{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry *m_pReference = &fp_FirstReference(); // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: 'm_pReference' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pLate = fp_First(); // W (round 344): a call on the object while it is being initialized proves nothing by its result annotation, mp_Pool made before or not
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: 'm_pLate' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is{{.*}}
};
struct CApp : CPhaseActor
{
	void f_Slots()
	{
		m_pCurrent = *mp_Pool.f_IterateSlots(); // W (not reported by 2cf11641e6c3) a pointer Member stores
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_IterateSlots' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		auto It = mp_Pool.f_IterateSlots();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_IterateSlots' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		m_pCurrent = *It; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
		for (CEntry *p : mp_Pool)
			m_pCurrent = p; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
		m_pCurrent = mp_Pool.f_Slot(); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Slot' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		m_pCurrent = &*mp_Pool.f_Iterate(); // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C an element
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:18: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Iterate' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		m_pCurrent = mp_Pool.f_GetFirst(); // C
	}
	void f_Keys()
	{
		CDerivedKey Derived;
		m_pCurrent = mp_Pool.f_Find(Derived); // W (not reported by 2cf11641e6c3) the argument's own type can refer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
		m_pCurrent = mp_Pool.f_Find(CKey{}); // C
	}
	TCFuture<int> f_Credit()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CDerivedKey Derived;
		CEntry *p = mp_Pool.f_Find(Derived);
		co_await fg_Suspend();
		co_return p->m_Value; // C (Assignment 56: NB::TCPool is listed, NodeStableContainers, so its lookup gives its own entry: the lists' trust)
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
