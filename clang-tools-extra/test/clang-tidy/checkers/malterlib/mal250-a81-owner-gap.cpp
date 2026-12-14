// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 81 item 4 (the Owner rule's gap, adopted; R5): the credit of a removal by the key the call made fresh
// holds only when no removal by the same key from the same collection is on a way from the key's making to it: a
// direct removal by the key, or a scope guard's end running a closure that removes by it (the second real-code
// audit's D18). A cleanup run through code that isn't seen stays the stated limit L13 (D17). Lines marked W must warn,
// C must stay clean.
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
		mp_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy, but is{{.*}}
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
		{ auto InnerCleanup = g_OnScopeExit / [this, InnerID] { mp_Owned.f_Remove(InnerID); }; } // C
		co_await fg_Dispatch([] {});
		mp_Owned.f_Remove(InnerID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy, but is{{.*}}
		co_return 0;
	}
	TCFuture<int> f_GuardReads()
	{
		auto const InnerID = fg_RandomID(mp_Owned);
		mp_Owned[InnerID];
		{ auto InnerRead = g_OnScopeExit / [this, InnerID] { (void)mp_Owned.f_FindEqual(InnerID); }; } // C
		co_await fg_Dispatch([] {});
		mp_Owned.f_Remove(InnerID); // C: the guard's closure only reads by the key
		co_return 0;
	}
	void f_OtherCollection(CApp *_pOther) // the removal from another object's collection by the key is its own report
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		_pOther->mp_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy, but is{{.*}}
		mp_Owned.f_Remove(Key); // C: by the key from this collection, no removal from it before
	}
	void f_Loop(int _n)
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		for (int i = 0; i < _n; ++i)
			mp_Owned.f_Remove(Key); // W: the next turn removes by the key again
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy, but is{{.*}}
	}
	TCFuture<int> f_GuardOnly()
	{
		auto const InnerID = fg_RandomID(mp_Owned);
		mp_Owned[InnerID];
		auto InnerCleanup = g_OnScopeExit / [this, InnerID] { mp_Owned.f_Remove(InnerID); }; // C
		co_await fg_Dispatch([] {});
		co_return 0;
	}
};

