// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -check-suffix=WALK -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// The phase rows in an Objective-C block (Assignment 64, the review's A1):
// a block is a closure that leaves, never called in place, its body verified
// as part of the function it is written in, which the report names (it
// crashed: the block's root had no name). Both engines report the same.

#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	CApp *mp_pOther = nullptr;
	CApp()
	{
		^{ mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'CApp'{{.*}}
		// CHECK-MESSAGES-WALK: :[[@LINE-2]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'CApp'{{.*}}
	}
	void f_Method()
	{
		^{ mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Method'{{.*}}
		// CHECK-MESSAGES-WALK: :[[@LINE-2]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Method'{{.*}}
	}
	void f_Other()
	{
		CApp *pOther = mp_pOther;
		^{ pOther->mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Other'{{.*}}
		// CHECK-MESSAGES-WALK: :[[@LINE-2]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Other'{{.*}}
	}
	void f_Lookup()
	{
		^{ (void)mp_Items.f_FindEqual(1); }(); // C
	}
};
