// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D20: an assignment to a LOCAL owner that holds nothing on every way to it ends nothing: it was made by default (or from a
// null pointer) and nothing that reaches the assignment has written it since, nor does a way round lead back to it without
// making it again. The companion of "a local pointer null on every way to a holder event designates no object". An owner
// made from something, assigned before, or assigned in a loop it was made outside of, holds something: its end is a holder
// event. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CState
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items;
};
using CShared = NMib::NStorage::TCSharedPointer<CState>;
struct CApp : NMib::NConcurrency::CActor
{
	CShared mp_pState;

	void f_Default() { CShared pLocal; pLocal = mp_pState; (void)pLocal; } // C: holds nothing
	void f_Twice() { CShared pLocal; pLocal = mp_pState; pLocal = mp_pState; } // W: the second assignment ends what the first gave it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	void f_Copy() { CShared pLocal = mp_pState; pLocal = mp_pState; } // W: made from the member
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	void f_LoopInside() { for (int i = 0; i < 2; ++i) { CShared pLocal; pLocal = mp_pState; } } // C: made again each turn
	void f_LoopOutside() { CShared pLocal; for (int i = 0; i < 2; ++i) pLocal = mp_pState; } // W: the next turn ends what this one gave it
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	void f_Member() { mp_pState = mp_pState; } // W: a member owner holds something
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
};
