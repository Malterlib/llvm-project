// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The own object of the actor is proven by what it is made from, not by its name (the phase audit's F5): `this`; the
// member the framework macro DMibDelegatedActorImplementation declares, told by the macro it is declared in, read on an
// own object; a local or a capture initialized from one of those and never given another value. A name ending in
// `This` proves nothing: a local named `pThis` given another object (G06 in a constructor, P13 in a Destroy function),
// a parameter `_pThis` of a member function (P14) and a member `mp_pThis` that points to another object (X04) are
// another object, whose collections lose entries outside its phases. Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"

using CMap = NMib::NContainer::TCMap<int, int>;

namespace NOwn
{
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		CApp *mp_pThis = nullptr;

		CApp(CApp *_pOther)
		{
			CApp *pThis = _pOther; pThis->mp_Map.f_Clear(); // W G06 another object through a local named pThis
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		}
		CApp()
		{
			CApp *pThis = this; pThis->mp_Map.f_Clear(); // C the own object in its constructor
		}
		DMibActorPhase(Destroy) void f_P13(CApp *_pOther) { CApp *pThis = _pOther; pThis->mp_Map.f_Clear(); } // W P13
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		DMibActorPhase(Destroy) void f_P13C() { CApp *pThis = this; pThis->mp_Map.f_Clear(); } // C a real copy of this
		DMibActorPhase(Destroy) void f_P13CC() { auto pThis = this; auto pSame = pThis; pSame->mp_Map.f_Clear(); } // C a copy of a copy
		DMibActorPhase(Destroy) void f_P14(CApp *_pThis) { _pThis->mp_Map.f_Clear(); } // W P14 a parameter named _pThis
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		DMibActorPhase(Destroy) void f_P14C() { auto pThis = this; [pThis] { pThis->mp_Map.f_Clear(); }(); } // C a capture of a copy
		DMibActorPhase(Destroy) void f_P14CI() { [pThis = this] { pThis->mp_Map.f_Clear(); }(); } // C an init capture of this
		DMibActorPhase(Destroy) void f_X04() { mp_pThis->mp_Map.f_Clear(); } // W X04 another object through a member named mp_pThis
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		DMibActorPhase(Destroy) void f_X04L() { CApp *pThis = mp_pThis; pThis->mp_Map.f_Clear(); } // W X04 through a local
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		DMibActorPhase(Destroy) void f_Reassigned(CApp *_pOther) { CApp *pThis = this; pThis = _pOther; pThis->mp_Map.f_Clear(); } // W given another value
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
	};

	// A delegated implementation: the member the framework macro declares points to the actor.
	struct CProtocol
	{
		DMibDelegatedActorImplementation(CApp);
		void f_Normal() { m_pThis->mp_Map.f_Clear(); } // W the actor's collection in a normal function
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Map' is declared to lose entries only in Destroy{{.*}}
		DMibActorPhase(Destroy) void f_Destroy() { m_pThis->mp_Map.f_Clear(); } // C the actor's own object in Destroy
		DMibActorPhase(Destroy) void f_DestroyLocal() { auto pThis = m_pThis; pThis->mp_Map.f_Clear(); } // C a copy of it
		DMibActorPhase(Destroy) void f_DestroyCapture() { auto pThis = m_pThis; [pThis] { pThis->mp_Map.f_Clear(); }(); } // C
	};

	// The same member written by hand in a class that isn't an actor: a STOPPED kind (REDESIGN-STATE.md Assignment 48
	// item 2), kept by its name until the coordinator decides: such a helper holds the actor it is made with
	// (CActorInternal, a guard `CStopper{this}`), which nothing here verifies. Silent as before.
	struct CNotDelegated
	{
		CApp *m_pThis = nullptr;
		DMibActorPhase(Destroy) void f_Destroy() { m_pThis->mp_Map.f_Clear(); } // C (stopped kind)
		DMibActorPhase(Destroy) void f_DestroyLocal() { auto pThis = m_pThis; pThis->mp_Map.f_Clear(); } // C (stopped kind)
	};
}
