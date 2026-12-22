// RUN: %check_clang_tidy -check-suffixes=STORE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=CALLEE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DCALLEE_UNIT

// The entry credits without a condition on what is called between the lookup and the store (CONTRACTS.md §2.3, the
// design design-entries-3 §3): every removal outside the Member's phases is the phase rule's to report where it is made,
// in whatever unit. Kept (the narrow condition): a credit is withdrawn where the function gives a non-const view of
// the actor, of a holder of the Member on its path, or of the Member to FOREIGN code, a callee without a body declared
// in a system header, which no check verifies (the design's probes K-k1, k2: reported); a callee without a body that
// the checks own is compiled with them where its body is, which reports the removal there (two units of one program).
// A plain lookup kept in a local had no condition before and has none now (K-k3: a stated limit, silent in every
// engine; STOPPED as a new condition). The Owner part of (a): `DMibActorEntriesOf` in a pointer form of a Member that loses entries by Owner is a
// misuse (the design's X-o3, X-o4). Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-a48-foreign-library.h"

namespace NA48
{
	struct CE { int m_V = 0; };
	using CMap = NMib::NContainer::TCMap<int, CE>;
	template <typename F> void fg_Visit(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); }
	void fg_OwnedLibrary(CApp &_App); // a callee the checks own, its body in the other unit
	struct CState
	{
		CState() = default;
		CState(CState const &) = delete;
		CState &operator = (CState const &) = delete;
		DMibActorEntries(Destroy) CMap m_Items;
		DMibActorEntriesOf(m_Items) CE *m_pCur = nullptr;
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		DMibActorEntriesOf(mp_Map) CE *mp_pCur = nullptr;
		CState mp_State;
#ifndef CALLEE_UNIT
		// Foreign: the credit withdrawn.
		void k1(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_ForeignLibrary(*this); mp_pCur = p; }); } // W K-k1 in place
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:109: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map'{{.*}}
		// K-k2, K-k3: an iterator dereferenced and a plain lookup kept in a local had no condition on what is called
		// before and have none now: STOPPED (a new condition on those credits is the coordinator's decision), silent as
		// in every engine before (the design's stated limit L1).
		void k2() { auto It = mp_Map.f_GetIterator(); fg_ForeignLibrary(*this); mp_pCur = &*It; } // W? K-k2, silent
		void k3(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_ForeignLibrary(*this); mp_pCur = p; } // W? K-k3, silent
		void kHolder(int _K) { CE *p = mp_State.m_Items.f_FindEqual(_K); fg_Visit([&](int) { fg_ForeignState(mp_State); mp_State.m_pCur = p; }); } // W a holder given
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:133: warning: 'm_pCur' is declared to point to an entry of 'm_Items'{{.*}}
		void kHolderC(int _K) { CE *p = mp_State.m_Items.f_FindEqual(_K); fg_Visit([&](int) { mp_State.m_pCur = p; }); } // C its control
		void kConst(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_ForeignRead(*this); mp_pCur = p; }); } // C a const view
		void kOther(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_ForeignState(mp_State); mp_pCur = p; }); } // C a holder of another Member
		// Owned, without a body here: credited; the removal is reported in the unit with the body.
		void o1(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_OwnedLibrary(*this); mp_pCur = p; }); } // C here (k1's owned form)
		void o2() { auto It = mp_Map.f_GetIterator(); fg_OwnedLibrary(*this); mp_pCur = &*It; } // C here (k2's owned form)
		void o3(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_OwnedLibrary(*this); mp_pCur = p; } // C here (k3's owned form)
		// A removal by name between: the phase rule reports it where it is; the entry credit has no condition on it.
		void r1(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { mp_Map.f_Remove(_K); mp_pCur = p; }); } // W the phase report
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:73: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
#endif
	};

	// The pointer form of a Member that loses entries in normal operation: a misuse, credits nothing.
	struct COwned : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) TCMap<CStr, CE> mp_Owned;
		DMibActorEntriesOf(mp_Owned) CE *mp_pOwned = nullptr; // W misuse
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:36: warning: 'mp_pOwned' is declared to hold entries of 'mp_Owned' (DMibActorEntriesOf), but 'mp_Owned' loses entries in normal operation{{.*}}
// CHECK-MESSAGES-CALLEE: :[[@LINE-2]]:36: warning: 'mp_pOwned' is declared to hold entries of 'mp_Owned' (DMibActorEntriesOf), but 'mp_Owned' loses entries in normal operation{{.*}}
#ifndef CALLEE_UNIT
		void x3() { auto Key = fg_RandomID(mp_Owned); CE *p = &mp_Owned[Key]; fg_Visit([&](int) { mp_Owned.f_Remove(Key); mp_pOwned = p; }); } // C X-o3 (the misuse) [switch: W, R3 section 5 / D3]
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:93: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void x4() { auto Key = fg_RandomID(mp_Owned); mp_pOwned = &mp_Owned[Key]; mp_Owned.f_Remove(Key); } // W X-o4 (the misuse)
#endif
	};

#ifdef CALLEE_UNIT
	void fg_OwnedLibrary(CApp &_App)
	{
		_App.mp_Map.f_Clear(); // W the removal, reported in the unit that defines the callee
// CHECK-MESSAGES-CALLEE: :[[@LINE-1]]:3: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
#endif
}
