// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// The phase rows in an Objective-C block: a block is a closure that leaves,
// never called in place, its body verified as part of the function it is
// written in, which the report names.

#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	CApp *mp_pOther = nullptr;
	CApp()
	{
		^{ mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Method()
	{
		^{ mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Other()
	{
		CApp *pOther = mp_pOther;
		^{ pOther->mp_Items.f_Clear(); }(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Lookup()
	{
		^{ (void)mp_Items.f_FindEqual(1); }(); // C
	}
	// A block that leaves capturing a pointer to it: captured by a block.
	void (^mp_fKept)() = nullptr;
	void f_Captured()
	{
		auto *p = &mp_Items;
		mp_fKept = ^{ p->f_Clear(); }; // W
		// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here where the body doesn't follow it,, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
};
