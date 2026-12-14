// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=UNION %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs -fblocks

// The decided verdict for an Objective-C message send given a collection declared DMibActorEntries (the log of
// 2026-12-13: a message send is a call of code that isn't known), built in Assignment 81 (item 3): the rows give it
// away in every function, also in a function of the phases and a constructor. The walk (off) is silent.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<CStr, int>;

struct CState { DMibActorEntries(Destroy) CMap m_Items; };
@interface CObjTaker
- (void)take:(CMap &)_Items;
- (void)read:(CMap const &)_Items;
- (void)takeState:(CState *)_pState;
- (void)readState:(CState const *)_pState;
- (int)count;
@end
CObjTaker *g_pObjTaker;

// (objc-message-send: built, Assignment 81.)
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
		co_return 0;
	}
	CState mp_State;
	void f_ByTypes()
	{
		[g_pObjTaker read:mp_Items]; // C: by a reference to const, read
		[g_pObjTaker readState:&mp_State]; // C: a holder by a pointer to const
		[g_pObjTaker takeState:&mp_State]; // W: a holder by a non-const pointer, given away
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'm_Items' is given away here, to 'takeState:', where the check can't follow it{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'm_Items' is given away here, to 'takeState:', where the check can't follow it{{.*}}
		if ([g_pObjTaker count] > 0) // C: what a message gives is no view
			mp_Items.f_FindEqual(CStr());
	}
	void f_Normal()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
	}
	CApp()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'mp_Items' is given away here, to 'take:', where the check can't follow it{{.*}}
	}
};
