// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// The decided verdict for an Objective-C message send given a collection declared DMibActorEntries: a message send is
// a call of code that isn't known, so the collection is given away in every function, also in a function of the
// phases and a constructor.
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
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
		co_return 0;
	}
	CState mp_State;
	void f_ByTypes()
	{
		[g_pObjTaker read:mp_Items]; // C: by a reference to const, read
		[g_pObjTaker readState:&mp_State]; // C: a holder by a pointer to const
		[g_pObjTaker takeState:&mp_State]; // C: a holder by a non-const pointer, given away [switch R2: reported where the rule puts it]
		if ([g_pObjTaker count] > 0) // C: what a message gives is no view
			mp_Items.f_FindEqual(CStr());
	}
	void f_Normal()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
	}
	CApp()
	{
		[g_pObjTaker take:mp_Items];
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
	}
};
