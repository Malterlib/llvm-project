// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 81 item 4 built the Owner rule's gap (R5 (7): no removal by the same key on a way from the key's making);
// the coordinator reversed that decision on 2026-12-14 (Assignment 82, after the tenth review: it reported the
// documentation's own cleanup idioms). These are now tests of the stated limit L13: the Owner credit does not look at
// whether the entry the key named was already removed, by the call's own cleanup or directly; a key used again after
// its entry is gone is not reported (f_Twice, f_Guard, f_Loop: the second real-code audit's D18 shape; D17 likewise).
// A removal from another object's collection by the key stays reported (R5 (3)). Lines marked W must warn, C must stay
// clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CKeyed mp_Owned;
	void f_Twice()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(Key);
		mp_Owned.f_Remove(Key); // C: L13, the key used again after its entry is gone
	}
	void f_Once() // C
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(Key); // C
	}
	void f_Branches(bool _b) // C
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		if (_b)
			mp_Owned.f_Remove(Key); // C
		else
			mp_Owned.f_Remove(Key); // C
	}
	TCFuture<int> f_Guard()
	{
		auto const InnerID = fg_RandomID(mp_Owned);
		mp_Owned[InnerID];
		{ auto InnerCleanup = g_OnScopeExit / [this, InnerID] { mp_Owned.f_Remove(InnerID); }; } // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_await fg_Dispatch([] {});
		mp_Owned.f_Remove(InnerID); // W: L13, after the guard's removal by the key [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_return 0;
	}
	TCFuture<int> f_GuardReads()
	{
		auto const InnerID = fg_RandomID(mp_Owned);
		mp_Owned[InnerID];
		{ auto InnerRead = g_OnScopeExit / [this, InnerID] { (void)mp_Owned.f_FindEqual(InnerID); }; } // C
		co_await fg_Dispatch([] {});
		mp_Owned.f_Remove(InnerID); // W: the guard's closure only reads by the key [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_return 0;
	}
	void f_OtherCollection(CApp *_pOther) // the removal from another object's collection by the key is its own report
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		_pOther->mp_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		mp_Owned.f_Remove(Key); // C: by the key from this collection, no removal from it before
	}
	void f_Loop(int _n)
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		for (int i = 0; i < _n; ++i)
			mp_Owned.f_Remove(Key); // W: L13, the next turn removes by the key again [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	TCFuture<int> f_GuardOnly()
	{
		auto const InnerID = fg_RandomID(mp_Owned);
		mp_Owned[InnerID];
		auto InnerCleanup = g_OnScopeExit / [this, InnerID] { mp_Owned.f_Remove(InnerID); }; // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_await fg_Dispatch([] {});
		co_return 0;
	}
};

