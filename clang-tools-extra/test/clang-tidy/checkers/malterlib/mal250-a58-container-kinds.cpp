// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 58 item 1: the KIND of a node-stable container is configuration. An entry of NodeStableContainers may
// carry it, `Name=map` (the element is the template's second argument), `Name=set` and `Name=list` (the first), or
// `Name=kind,index` (the argument given); the framework's five are built in with theirs (`NMib::NContainer::TCSetWithPool
// =set`), so a pooled set's element is its key, not the pool policy that a guess from the parameter names took. An
// entry without a kind keeps the inference. Also: an explicit-object function called through `->` on a local pointer to
// the collection is called on the collection (receiverCallOf), an lvalue object, so nothing is consumed. Lines marked
// // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NMib::NContainer
{
	struct CSortDefault {};
	struct CAllocatorVirtual {};
	struct CPoolTypeFreeableSmall {};
	struct CNoLock {};

	// As Malterlib_Container_SetWithPool.h declares it: the pool and lock policies after the key, whose names say
	// neither key nor policy.
	template
	<
		typename t_CKey
		, typename t_CCompare = CSortDefault
		, typename t_CAllocator = CAllocatorVirtual
		, unsigned long t_GrowSize = 128
		, typename t_CPoolType = CPoolTypeFreeableSmall
		, typename t_CLockType = CNoLock
	>
	struct TCSetWithPool
	{
		t_CKey const *f_FindEqual(t_CKey const &_Key) const;
		t_CKey const *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};
}

namespace NKinds
{
	// A map whose pool comes first: `NKinds::TCPoolMap=map,2` (the lit options file) names its element by index.
	template <typename t_CPool, typename t_CKey, typename t_CValue>
	struct TCPoolMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
	};

	struct CEntry
	{
		int m_Value = 0;
	};
	struct CPool {};
	void fg_Other();

	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator = (CInternal const &) = delete;

		TCSetWithPool<CStr> m_Set;
		DMibActorEntryCleared(m_Set) CStr const *m_pSet = nullptr; // C (the element is the key)
		TCSetWithPool<int> m_Ints;
		DMibActorEntryCleared(m_Ints) int const *m_pInt = nullptr; // C
		TCPoolMap<CPool, int, CEntry> m_Pooled;
		DMibActorEntryCleared(m_Pooled) CEntry *m_pPooled = nullptr; // C (the third argument, by the index)
		TCPoolMap<CPool, int, CEntry> m_Pooled2;
		DMibActorEntryCleared(m_Pooled2) CPool *m_pPool = nullptr; // W
		// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_pPool' is declared to be cleared with the entry of 'm_Pooled2' it points to (DMibActorEntryCleared), but its type doesn't point to an element of that member; it credits nothing [malterlib-actor-phase]

		void f_SetCleared(CStr _Key)
		{
			m_pSet = nullptr; // C
			m_Set.f_Remove(_Key); // C
		}
		void f_SetNotCleared(CStr _Key)
		{
			m_Set.f_Remove(_Key); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Set' loses an entry here, but 'm_pSet', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_SetCallBetween(CStr _Key)
		{
			m_pSet = nullptr;
			fg_Other();
			m_Set.f_Remove(_Key); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Set' loses an entry here, but 'm_pSet', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_SetStore(CStr _Key)
		{
			m_pSet = m_Set.f_FindEqual(_Key); // C
		}
		void f_SetStoreOther(CStr const &_Key)
		{
			m_pSet = &_Key; // W
			// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pSet' is declared to point to an entry of 'm_Set' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one{{.*}}
		}
		void f_IntsCleared()
		{
			m_pInt = nullptr; // C
			m_Ints.f_Clear(); // C
		}
		void f_IntsNotCleared()
		{
			m_Ints.f_Clear(); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Ints' loses an entry here, but 'm_pInt', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_PooledCleared(int _Key)
		{
			m_pPooled = nullptr; // C
			m_Pooled.f_Remove(_Key); // C
		}
		void f_PooledNotCleared(int _Key)
		{
			m_Pooled.f_Remove(_Key); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Pooled' loses an entry here, but 'm_pPooled', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		CApp(CApp const &) = delete;
		CApp &operator = (CApp const &) = delete;

		DMibActorEntries(Destroy) TCSetWithPool<CStr> mp_Set;
		DMibActorEntriesOf(mp_Set) CStr const *mp_pCurrent = nullptr; // C (the element is the key)

		void f_Look(CStr _Key)
		{
			mp_pCurrent = mp_Set.f_FindEqual(_Key); // C
		}
		void f_Prune()
		{
			mp_Set.f_Clear(); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	};
}

namespace NThroughPointer
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		TCMap();
		TCMap(TCMap const &_Other);
		template <typename tf_CThis>
		TCMap f_Xor(this tf_CThis &&_This, TCMap const &_Right);
		bool f_Remove(t_CKey const &_Key);
	};
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	using CMap = TCMap<int, int>;

	struct CApp : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;

		void f_Copy(CMap const &_Other)
		{
			CMap *pMap = &mp_Map;
			(void)pMap->f_Xor(_Other); // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C (an lvalue object: a copy)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Map' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		}
		void f_CopyReference(CMap const &_Other)
		{
			CMap &Map = mp_Map;
			(void)Map.f_Xor(_Other); // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Map' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		}
		void f_Consumed(CMap const &_Other)
		{
			CMap *pMap = &mp_Map;
			(void)fg_Move(*pMap).f_Xor(_Other); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Move', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly b{{.*}}
		}
		void f_Removed(int _Key)
		{
			CMap *pMap = &mp_Map;
			pMap->f_Remove(_Key); // W
			// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		}
	};
}
