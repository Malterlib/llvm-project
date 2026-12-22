// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d05-lists.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d05-lists.cpp: lists by name (T1, section 4, L1, H6/H7, R1.1), listed own code and related classes.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;

namespace NL
{
	struct CEntry
	{
		int m_Value = 0;
	};
	using CEntries = TCMap<int, CEntry>;
	namespace NC = NMib::NContainer;
	void fg_Swap(CEntries &_A, CEntries &_B);
	CEntries fg_Exchange(CEntries &_A, CEntries &&_B);
	struct CMapDerived : CEntries
	{
	};
	struct CUnlistedMap
	{
		void f_Clear();
		void f_Remove(int _Key);
	};
	inline namespace NV1
	{
		// Matched by the unqualified entry TCPool (L1).
		template <typename T>
		struct TCPoolBase
		{
			void f_Clear();
		};
		template <typename T>
		struct TCPool : TCPoolBase<T>
		{
			T *f_Find(int _Key);
			T *f_GetFirst();
			void f_Wipe() { this->f_Clear(); }
			void f_WipeTwice() { f_Wipe(); }
			void f_WipeLambda() { [this] { this->f_Clear(); }(); }
			T **f_Slot();
		};
	}
	struct CHolder
	{
		DMibActorEntries(Destroy) CEntries m_Items;
	};

	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		DMibActorEntries(Destroy) NC::TCMap<int, CEntry> mp_Aliased;
		DMibActorEntries(Destroy) CMapDerived mp_Derived; // W: a class derived from a listed container: a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Derived' is declared DMibActorEntries, but its type, 'CM{{.*}}
		DMibActorEntries(Destroy) CUnlistedMap mp_Unlisted; // W: a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Unlisted' is declared DMibActorEntries, but its type, 'C{{.*}}
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
		CHolder mp_Holder;
		CEntries *mp_pKept = nullptr;
		CEntry **mp_ppSlot = nullptr;
		void (CEntries::*mp_pfClear)() = nullptr;

		void f_L01() { mp_Derived.f_Clear(); } // C: credits nothing
		void f_L02() { mp_Unlisted.f_Clear(); } // C
		void f_L03() { mp_Aliased.f_Clear(); } // W: through a namespace alias
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Aliased' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L04() { mp_Pool.f_Clear(); } // W: a removing function of a base of the listed class
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L05() { mp_Pool.f_Wipe(); } // W: a function of the collection whose body removes on its object
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Wipe' here without the authority of those phases on its own object (names rule N1a)
		void f_L06() { mp_Pool.f_WipeTwice(); } // W?: two levels (see the report)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_WipeTwice' here without the authority of those phases on its own object (names rule N1a)
		void f_L07() { mp_Pool.f_WipeLambda(); } // W?: in a lambda of its body (see the report)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_WipeLambda' here without the authority of those phases on its own object (names rule N1a)
		void f_L08() { auto pf = &CEntries::f_Clear; (mp_Items.*pf)(); } // W: a pointer that can only be f_Clear
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
		void f_L09() { mp_pfClear = &CEntries::f_Clear; (mp_Items.*mp_pfClear)(); } // W: given away (H6)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
		void f_L10() { bool (CEntries::*pf)(int const &) = &CEntries::f_Remove; (mp_Items.*pf)(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
		void f_L11() { CEntries Other; fg_Swap(mp_Items, Other); } // W: swapped
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is swapped here without the authority of those phases on its own object (names rule N1e)
		void f_L12() { fg_Exchange(mp_Items, CEntries{}); } // W: exchanged
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is exchanged here without the authority of those phases on its own object (names rule N1e)
		void f_L13() { static_cast<CMapDerived &>(mp_Items).f_Clear(); } // W: the same object as a derived class
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_L14() { mp_Items.~TCMap(); } // W: destroyed
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is ended here without the authority of those phases on its own object (names rule N1e)
		void f_L15() { mp_ppSlot = mp_Pool.f_Slot(); } // W: a view of the representation kept
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Slot' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_L16() { CEntry *p = mp_Pool.f_Find(1); (void)p; } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C: an entry (L7)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Find' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_L17() { auto Items = mp_Items; Items.f_Clear(); } // C: a copy
		void f_L18() { mp_Items.f_FindEqual(1); } // C: a lookup
		void f_L19() { auto It = mp_Items.f_GetIterator(); It.f_Remove(); } // W: through a handle
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void f_L20() { mp_pKept = &mp_Holder.m_Items; } // W: kept
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but it is stored here into 'mp_pKept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	};
}

// Listed own code and the classes related to a listed container (section 4: "never walked"; the related classes of
// the container's own namespace).
namespace NL2
{
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CState;
	struct CApp;
	template <typename T>
	struct TCPool
	{
		struct CIterator
		{
			CState *f_State() const;
			void f_Next();
		};
		CIterator f_GetIterator();
		T *f_GetFirst();
		void f_ResetHolder(CState &_State);
		void f_ClearApp(CApp *_pApp);
		template <typename U>
		void f_ResetOther(U &_Other) { _Other = {}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	};
	struct CState
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items;
		void f_Early() { m_Items.f_Clear(); } // W: the holder's own code, defined before the pool is used
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_Late();
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
		TCPool<CEntry> mp_Pool;
		CState mp_State;
		void f_M01() { auto It = mp_Pool.f_GetIterator(); (void)It; } // C
		void f_M02() { mp_Pool.f_ResetHolder(mp_State); } // W: a holder given by non-const reference to a listed container's own function
		void f_M03() { mp_Pool.f_ClearApp(this); } // C: the actor isn't a holder handed out; the removal is in the body
		void f_M04() { mp_Pool.f_ResetOther(mp_State); } // C: R4 (the definition's own example) [switch R1: a holder handed on keeps its annotation]
		void f_M05() { mp_State.f_Early(); mp_State.f_Late(); } // C
	};
	template <typename T>
	void TCPool<T>::f_ResetHolder(CState &_State) { _State.m_Items.f_Clear(); } // W?: listed own code (see the report)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	template <typename T>
	void TCPool<T>::f_ClearApp(CApp *_pApp) { _pApp->mp_Items.f_Clear(); } // W?: listed own code (see the report)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	inline void CState::f_Late() { m_Items.f_Clear(); } // W: the holder's own code, defined after the pool is used
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	template struct TCPool<CEntry>;
}
