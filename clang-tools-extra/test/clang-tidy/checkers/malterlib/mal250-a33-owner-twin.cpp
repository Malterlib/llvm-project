// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 33, item 4 (CONTRACTS.md §2.3 "Usability on real actors", P6; the new engine only): an argument bound to
// a parameter by reference to non-const of a member function of a declared owner (OwnerTypes TCVector=buffer, the
// object's own type) that has a const twin for that parameter (an overload of the same name, not deleted, the same
// object, the same parameters but that one, `T const &`) is judged as given to that twin: made const, so an annotated
// pointer bound to it is no view leaving (the real TCVector's `f_Insert(t_CData &)` beside `f_Insert(t_CData const &)`,
// which a non-const lvalue selects). The trust of A3 / A4: an owner's non-const overload with a const twin does what the
// twin does.
// A local proven by all its stores and bound so keeps its proof when that binding is the only thing that takes its
// address (design (b): the entries rule reads where the cells pass recorded the taking; the cells pass is unchanged).
// The wrong programs stay reported: a class that isn't a declared owner with the same overload pair (the slot leaves),
// an overload without a const twin, an xvalue, what isn't an entry.
#include "malterlib-actor-phase.h"

namespace NA33Twin
{
	struct CEntry { int m_Value = 0; };
	template <typename T>
	struct TCPool { T *f_GetFirst(); };
	// A declared owner by name (OwnerTypes TCVector=buffer), with the real TCVector's overloads.
	template <typename t_CData>
	struct TCVector
	{
		using value_type = t_CData;
		t_CData &f_Insert(t_CData const &_Data);
		t_CData &f_Insert(t_CData &_Data);
		t_CData &f_Insert(t_CData &&_Data);
		void f_Exchange(t_CData &_Data);
		void f_Exchange(t_CData &_Data, int _iWhere);
		void f_Exchange(t_CData const &_Data, int _iWhere) const;
		void f_Put(t_CData const &_Data) = delete;
		void f_Put(t_CData &_Data);
	};
	template <typename t_CData>
	struct TCNotAnOwner // not a declared owner: no twin trust
	{
		using value_type = t_CData;
		void f_Insert(t_CData const &_Data);
		void f_Insert(t_CData &_Data);
	};

	void fg_KeepRef(CEntry *&_p);
	void fg_KeepPointer(CEntry **_pp);

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
		DMibActorEntriesOf(mp_Pool) TCVector<CEntry *> mp_Ordered;
		DMibActorEntriesOf(mp_Pool) TCNotAnOwner<CEntry *> mp_Other;
		DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
		TCVector<CEntry *> mp_Unannotated;

		void f_Twins(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
		{
			mp_Ordered.f_Insert(mp_pCur); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Ordered.f_Insert(_pEntry); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:4: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Unannotated.f_Insert(mp_pCur); // W-old (an owner that isn't annotated: judged as its twin too)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			CEntry *pEntry = mp_pCur;
			mp_Ordered.f_Insert(pEntry); // W-old (P6 design (b): taken only by this binding)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
		}
		void f_LocalsWrong(CEntry *_pForeign)
		{
			CEntry *pAlso = mp_pCur;
			mp_Ordered.f_Insert(pAlso); // W: also bound to a reference to non-const elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			fg_KeepRef(pAlso);
			CEntry *pAddress = mp_pCur;
			fg_KeepPointer(&pAddress);
			mp_Ordered.f_Insert(pAddress); // W: its address taken elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			CEntry *pOther = mp_pCur;
			TCNotAnOwner<CEntry *> Other;
			Other.f_Insert(pOther);
			mp_Ordered.f_Insert(pOther); // W: given to a non-owner's same-shaped overload pair
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			CEntry *pAfter = mp_pCur;
			mp_Ordered.f_Insert(pAfter); // W: stored into from a foreign pointer after the call
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			pAfter = _pForeign;
			mp_pCur = pAfter; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
		void f_TwinsWrong(CEntry *_pForeign, CApp &_Other)
		{
			CEntry *pForeign = _pForeign;
			mp_Ordered.f_Insert(pForeign); // W: not an entry
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			mp_Ordered.f_Insert(_Other.mp_pCur); // W: another object's entry
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
			mp_Other.f_Insert(mp_pCur); // W: not a declared owner (the slot leaves)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Unannotated.f_Exchange(mp_pCur); // W: no const twin (the slot leaves)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Unannotated.f_Exchange(mp_pCur, 1); // W: the overload with `T const &` is const, the object isn't the same
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Ordered.f_Insert(NMib::fg_Move(mp_pCur)); // W: an xvalue (moved from)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'mp_Ordered' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
			mp_Unannotated.f_Put(mp_pCur); // W: the twin is deleted
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
		}
	};
}
