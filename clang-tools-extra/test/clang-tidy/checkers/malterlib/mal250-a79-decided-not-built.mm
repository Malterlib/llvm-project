// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=UNION %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs -fblocks

// The decided verdict for an Objective-C message send given a collection declared DMibActorEntries (the log of
// 2026-12-13: a message send is a call of code that isn't known), pinned at what the check does today (see
// mal250-a79-decided-not-built.cpp). The walk (off) is silent; the rows refuse the functions.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<CStr, int>;

@interface CObjTaker
- (void)take:(CMap &)_Items;
@end
CObjTaker *g_pObjTaker;

// FIXME(objc-message-send): decided: given away in every function, also in a function of the phases and a
// constructor, instead of "not analysed".
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'fp_Destroy' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'fp_Destroy' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
		co_return 0;
	}
	void f_Normal()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'f_Normal' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'f_Normal' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
	}
	CApp()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES-ON: :[[@LINE-1]]:3: warning: 'CApp' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:3: warning: 'CApp' is not analysed by the malterlib checks because it uses an Objective-C expression that runs code{{.*}}
	}
};
