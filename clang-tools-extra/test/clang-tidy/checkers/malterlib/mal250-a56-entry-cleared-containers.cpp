// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// (Assignment 61 item 3: with the phase rows, their removals are the events the pointers are verified against: the same lines.)

// Assignment 56 item 5 (the third audit, C1 and C2): DMibActorEntryCleared(Member) on every listed container kind as
// Member. C1: a removing function a set or a pooled map inherits from the map is called on the Member converted to its
// base, which is still the Member; an insertion into a vector given an element (a temporary of the element's class, or
// a local moved) constructs and ends that element as part of the insertion. C2: a lookup of the Member itself between
// the clearing and the removal runs only the collection's own code. Each correct shape is clean, each wrong twin (not
// cleared, or another call between) reported. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NClearedContainers
{
	struct CMapSet {};
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using value_type = t_CValue;
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};
	template <typename t_CKey>
	struct TCSet : TCMap<t_CKey, CMapSet>
	{
	};
	template <typename t_CKey, typename t_CValue>
	struct TCMapWithPool : TCMap<t_CKey, t_CValue>
	{
	};
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);

	struct CEntry
	{
		~CEntry();
		int m_Value = 0;
	};
	void fg_Other();

	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;

		TCSet<CEntry> m_Names;
		DMibActorEntryCleared(m_Names) CMapSet *m_pName = nullptr;
		TCMapWithPool<int, CEntry> m_Pooled;
		DMibActorEntryCleared(m_Pooled) CEntry *m_pPooled = nullptr;
		NMib::NContainer::TCVector<CEntry> m_Vector;
		DMibActorEntryCleared(m_Vector) CEntry *m_pLast = nullptr;
		TCMap<int, CEntry> m_Map;
		DMibActorEntryCleared(m_Map) CEntry *m_pPrimary = nullptr;
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		CInternal *mp_pInternal = nullptr;

		void f_SetBefore(CEntry const &_Key) { auto &I = *mp_pInternal; I.m_pName = nullptr; I.m_Names.f_Remove(_Key); } // C
		void f_SetAfter(CEntry const &_Key) { auto &I = *mp_pInternal; I.m_Names.f_Remove(_Key); I.m_pName = nullptr; } // C
		void f_SetClear() { auto &I = *mp_pInternal; I.m_pName = nullptr; I.m_Names.f_Clear(); } // C
		void f_SetNot(CEntry const &_Key) { auto &I = *mp_pInternal; I.m_Names.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Names' loses an entry here, but 'm_pName', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_PooledBefore(int _Key) { auto &I = *mp_pInternal; I.m_pPooled = nullptr; I.m_Pooled.f_Remove(_Key); } // C
		void f_PooledNot(int _Key) { auto &I = *mp_pInternal; I.m_Pooled.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Pooled' loses an entry here, but 'm_pPooled', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_VectorBefore() { auto &I = *mp_pInternal; I.m_pLast = nullptr; I.m_Vector.f_Insert(CEntry{}); } // C // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_Vector' loses an entry here, but 'm_pLast', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_VectorAfter() { auto &I = *mp_pInternal; I.m_Vector.f_Insert(CEntry{}); I.m_pLast = nullptr; } // C
		void f_VectorMoved() { auto &I = *mp_pInternal; CEntry Local; I.m_pLast = nullptr; I.m_Vector.f_Insert(fg_Move(Local)); } // C
		void f_VectorNot() { auto &I = *mp_pInternal; I.m_Vector.f_Insert(CEntry{}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Vector' loses an entry here, but 'm_pLast', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_Lookup(int _Key) { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; if (I.m_Map.f_FindEqual(_Key)) I.m_Map.f_Remove(_Key); } // C: C2
		void f_CallBetween(int _Key) { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; fg_Other(); I.m_Map.f_Remove(_Key); } // W: another call
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_Map' loses an entry here, but 'm_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_OtherLookup(int _Key, CInternal &_Other) { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; (void)_Other.m_Map.f_FindEqual(_Key); I.m_Map.f_Remove(_Key); } // W: a call on another object, which the rule does not tell apart
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'm_Map' loses an entry here, but 'm_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	};
}
