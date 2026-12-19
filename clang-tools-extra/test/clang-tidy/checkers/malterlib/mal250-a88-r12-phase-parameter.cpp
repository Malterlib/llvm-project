// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d06b-phase-parameter.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d06b-phase-parameter.cpp: what a static function of a phase is given (T9: "an actor parameter of a static or
// free function of the phases, whose calls are verified to give it the own object").
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NPP
{
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
		CApp *mp_pOther = nullptr;
		NFunction::TCFunction<void ()> mp_fLater;
		DMibActorPhase(Destroy) static void fs_Clear(CApp *_pThis) { _pThis->mp_Items.f_Clear(); } // C
		DMibActorPhase(Destroy) static void fs_Fwd(CApp *_pThis) { fs_Clear(_pThis); } // C
		DMibActorPhase(Destroy) static void fs_Base(CPhaseActor *_pThis) { static_cast<CApp *>(_pThis)->mp_Items.f_Clear(); } // C FIXME(F3): the cast to another class of the actor parameter is the same object (decided, not yet built) [switch R2: reported where the rule puts it]
		DMibActorPhase(Destroy) void fp_Q01() { [p = mp_pOther] { fs_Clear(p); }(); } // C: another object, in a lambda
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_Q02() { mp_fLater = [this] { fs_Clear(this); }; } // C
		DMibActorPhase(Destroy) void fp_Q03() { fs_Fwd(this); fs_Base(this); } // C
		DMibActorPhase(Destroy) void fp_Q04() { fs_Fwd(mp_pOther); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_pThis' of the phase function 'fs_Fwd', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'fs_Fwd' runs only in the Destroy phase of its actor, but is{{.*}}
		DMibActorPhase(Destroy) void fp_Q05() { fs_Base(mp_pOther); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'fs_Base' runs only in the Destroy phase of its actor, but i{{.*}}
		DMibActorPhase(Destroy) void fp_Q06(bool _b) { fs_Clear(_b ? this : mp_pOther); } // C: either value
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_Q07() { CApp *p = this; p = mp_pOther; fs_Clear(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_Q08() { mp_fLater = [this] { fs_Clear(mp_pOther); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_Q09(CApp *_pOther) { fs_Clear(_pOther); } // W: a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
	};
}
