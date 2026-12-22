// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d06-phases.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d06-phases.cpp: phase declarations (T9, T10, the function phase rule, R5), and the silent outcome
// InItsPhaseOnParameter ("the parameter is the own object by the calls verified to give it").
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency-void.h"
using namespace NMib;
using namespace NMib::NConcurrency;

namespace NP
{
	struct CEntry
	{
		int m_Value = 0;
	};
	using CEntries = TCMap<int, CEntry>;
	struct CApp;
	extern CApp *g_pOther;
	TCFuture<void> fg_Work();
	struct CState
	{
		DMibActorEntries(Destroy) CEntries m_Items;
		DMibActorPhase(Destroy) void fp_Destroy() { m_Items.f_Clear(); } // C: a holder's phase function
	};
	struct CBase : CPhaseActor
	{
		DMibActorPhase(Destroy) virtual void fp_V();
		virtual void fp_W();
	};
	template <typename F>
	void fg_Invoke(F &&_f, CApp *_p) { _f(_p); }

	struct CApp : CBase
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		DMibActorEntries(Destroy, StopApp) CEntries mp_Both;
		DMibActorEntries(Destroy, Owner) TCMap<CStr, CEntry> mp_Owned;
		CState mp_State;
		CApp *mp_pOther = nullptr;
		NFunction::TCFunction<void ()> mp_fLater;

		void fp_V() override { mp_Items.f_Clear(); } // C: the phase of what it overrides
		DMibActorPhase(Destroy) void fp_W() override { mp_Items.f_Clear(); } // W: an override restricted to a phase its base doesn't have
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fp_W' runs only in Destroy, but overrides 'NP::CBase::fp_W'{{.*}}
		template <typename T>
		DMibActorPhase(Destroy) void fp_T(T) { mp_Items.f_Clear(); } // C: a member template of the phase
		DMibActorPhase(Destroy) static void fs_Clear(CApp *_pThis) { _pThis->mp_Items.f_Clear(); } // C: on its actor parameter
		DMibActorPhase(Destroy) static void fs_ClearOther(CApp *_pThis) { _pThis->mp_pOther->mp_Items.f_Clear(); } // W: another actor reached from it
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) static void fs_Reassigned(CApp *_pThis) { _pThis = g_pOther; _pThis->mp_Items.f_Clear(); } // W: the parameter given another object
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) static void fs_Copy(CApp *_pThis) { CApp *p = _pThis; if (!p->mp_pOther) p = g_pOther; p->mp_Items.f_Clear(); } // W: a local that may be another object
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) static void fs_Second(CApp *_pThis, CApp *_pSecond) { (void)_pThis; _pSecond->mp_Items.f_Clear(); } // C: each actor argument is verified at the calls
		DMibActorPhase(Destroy) static void fs_State(CState &_State) { _State.m_Items.f_Clear(); } // C: given a part of the own object
		DMibActorPhase(Destroy) static void fs_Both(CApp *_pThis) { _pThis->mp_Both.f_Clear(); } // C
		DMibActorPhase(Destroy, StopApp) void fp_Two() { mp_Items.f_Clear(); } // W: StopApp isn't among mp_Items's phases
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(StopApp) void fp_Stop() { mp_Both.f_Clear(); } // C
		void f_Helper() { mp_Items.f_Clear(); } // W: a non-phase helper
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void fp_CallsHelper() { f_Helper(); } // C: the removal is the helper's
		void f_P01() { fs_Clear(this); } // W: a phase function called outside its phase
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'fs_Clear' runs only in the Destroy phase of the actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_P02() { fs_Clear(this); fs_Second(this, this); fs_State(mp_State); fp_T(1); } // C
		DMibActorPhase(Destroy) void fp_P03() { fs_Clear(mp_pOther); } // C: given another object
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_P04() { fs_Second(this, mp_pOther); } // C: the second actor argument is another object
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_pSecond' of the phase function 'fs_Second', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'fs_Second' runs only in the Destroy phase of its actor, but{{.*}}
		DMibActorPhase(Destroy) void fp_P05() { fs_State(mp_pOther->mp_State); } // C: another actor's part
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_State' of the phase function 'fs_State', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'm_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'fs_State' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_P06() { auto pf = &CApp::fs_Clear; pf(this); } // W: a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		DMibActorPhase(Destroy) void fp_P07() { fg_Invoke(fs_Clear, this); } // W: given to a template, not called right away
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but {{.*}}
		void f_P08(int _n);
		DMibActorPhase(Destroy) void fp_P09(int _n) { if (_n) f_P08(_n - 1); mp_Items.f_Clear(); } // C
		DMibActorPhase(Destroy) void fp_P10() { mp_fLater = [this] { mp_Items.f_Clear(); }; } // C: a lambda made in the phase
		void f_P11() { mp_fLater = [this] { mp_Items.f_Clear(); }; } // W: made outside
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void fp_P12() { mp_State.fp_Destroy(); } // C
		void f_P13() { mp_State.fp_Destroy(); } // W: a holder's phase function called outside its phase
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'fp_Destroy' runs only in the Destroy phase of the actor, bu{{.*}}
		DMibActorPhase(Destroy) TCFuture<void> fp_P14() { auto fLater = [this]() -> TCFuture<void> { co_await fg_Work(); mp_Items.f_Clear(); co_return {}; }; co_await fLater(); co_return {}; } // C: a coroutine lambda made in the phase
		void f_P15() { auto Key = fg_RandomID(mp_Owned); mp_Owned[Key]; mp_fLater = [this, Key] { mp_Owned.f_Remove(Key); }; } // W: Owner, a cleanup kept [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_P16() { auto Key = fg_RandomID(mp_Owned); mp_Owned[Key]; CStr Other = Key; Other = "x"; mp_Owned.f_Remove(Other); } // W: a key that isn't the fresh one
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_P17() { auto Key = fg_RandomID(mp_Owned); mp_Owned[Key]; mp_pOther->mp_Owned.f_Remove(Key); } // W: another object's collection
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		DMibActorPhase(Destroy) void fp_P18() { fs_Reassigned(this); fs_Copy(this); fs_ClearOther(this); } // C: the removals are in the bodies
	};
	inline void CApp::f_P08(int _n) { if (_n) fp_P09(_n - 1); } // W: a phase function called from a normal one
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'fp_P09' runs only in the Destroy phase of the actor, but is{{.*}}
	DMibActorPhase(Destroy) inline void fg_Free(CApp &_App) { _App.mp_Items.f_Clear(); } // C: a free function of the phase on its actor parameter
	DMibActorPhase(Destroy) inline void fg_FreeAlias(CApp &_App) { CApp *p = &_App; p = g_pOther; p->mp_Items.f_Clear(); } // W: re-pointed
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	struct CUser : CPhaseActor
	{
		CApp *m_pApp = nullptr;
		DMibActorPhase(Destroy) void fp_Destroy2() { fg_Free(*m_pApp); } // C: another actor
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_App' of the phase function 'fg_Free', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'fg_Free' runs only in the Destroy phase of its actor, but i{{.*}}
	};
	struct CHelper
	{
		CApp *m_pApp = nullptr;
		DMibOwnActor CApp *m_pOwn = nullptr;
		DMibActorPhase(Destroy) void fp_D() { m_pApp->mp_Items.f_Clear(); } // W: not the own object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void fp_E() { m_pOwn->mp_Items.f_Clear(); } // W: the own actor [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}
