// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// (Assignment 61 item 3: with the phase rows, their removals are the events the pointers are verified against: the same lines.)

// Assignment 57 item 5 (the fourth audit, Q2 and Q3): DMibActorEntryCleared(Member). Q2: the Member's own `operator[]`
// and `operator()` (a lookup or an insertion of a listed container) between the clearing and the removal run only the
// collection's code, as its named lookups already do. Q3: a set's element is its key: a lookup of a listed set given a
// key of the element's own type gives the set's own entry, not the key, so the pointer stored from it is an entry.
// Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NClearedLookups
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using value_type = t_CValue;
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue &operator () (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
	};
	template <typename t_CKey>
	struct TCSet
	{
		template <typename tf_CKey>
		t_CKey *f_FindEqual(tf_CKey &&_Key);
		template <typename tf_CKey>
		t_CKey &operator [] (tf_CKey &&_Key);
		bool f_Remove(t_CKey const &_Key);
	};

	struct CName
	{
		int m_Value = 0;
	};
	struct CEntry
	{
		int m_Value = 0;
	};

	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;

		TCMap<int, CEntry> m_Map;
		TCMap<int, CEntry> m_Other;
		DMibActorEntryCleared(m_Map) CEntry *m_pEntry = nullptr;
		TCSet<CName> m_Set;
		TCSet<CName> m_OtherSet;
		DMibActorEntryCleared(m_Set) CName *m_pName = nullptr;
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		CInternal *mp_pInternal = nullptr;

		void f_Subscript(int _Key, int _New) { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_Map[_New]; I.m_Map.f_Remove(_Key); } // C: Q2
		void f_Call(int _Key, int _New) { auto &I = *mp_pInternal; I.m_pEntry = nullptr; (void)I.m_Map(_New); I.m_Map.f_Remove(_Key); } // C: Q2
		void f_SubscriptStore(int _Key, int _New) { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_Map[_New].m_Value = 1; I.m_Map.f_Remove(_Key); } // C: Q2 // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_Map' loses an entry here, but 'm_pEntry', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_OtherSubscript(int _Key, int _New) { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_Other[_New]; I.m_Map.f_Remove(_Key); } // W: another member's code
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'm_Map' loses an entry here, but 'm_pEntry', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)

		void f_SetFind(CName const &_Key) { auto &I = *mp_pInternal; I.m_pName = I.m_Set.f_FindEqual(_Key); } // C: Q3
		void f_SetSubscript(CName const &_Key) { auto &I = *mp_pInternal; I.m_pName = &I.m_Set[_Key]; } // C: Q3
		void f_SetIf(CName const &_Key) { auto &I = *mp_pInternal; if (auto *pName = I.m_Set.f_FindEqual(_Key)) I.m_pName = pName; } // C: Q3
		void f_SetKey(CName &_Key) { auto &I = *mp_pInternal; I.m_pName = &_Key; } // W: not an entry
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_pName' is declared to point to an entry of 'm_Set' and to be {{.*}}
		void f_OtherSet(CName const &_Key) { auto &I = *mp_pInternal; I.m_pName = I.m_OtherSet.f_FindEqual(_Key); } // W: another set's entry
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_pName' is declared to point to an entry of 'm_Set' and to be {{.*}}
	};
}
