// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 52 item 1c: DMibOwnActor on a REFERENCE data member (the real CloudManager and DistributedApp helpers,
// `CCloudManagerServer &mp_This` set from a constructor parameter every construction gives `*this`). A reference can't
// be bound again: a use that changes something through it changes the actor it refers to, not the member, so only its
// initializer is a store to verify. Each such use was reported as a change of the member "where what it is set to
// can't be told". A pointer member: a use through it changes what it points to, not the pointer (silent, as before);
// a store into the pointer and a change that can't be told stay verified. W: reported; C: clean.

#include "malterlib-actor-phase.h"

namespace NOwnActorReference
{
	struct CServer;
	struct CState
	{
		int m_X = 0;
		void f_Init();
	};
	// The real shape: the member and the constructor's parameter declared, the reference stored.
	struct CNotifications
	{
		CNotifications(DMibOwnActor CServer &_This) : mp_This(_This) {} // C
		void f_Init();
		DMibOwnActor CServer &mp_This;
	};
	// The pointer twin.
	struct CPointerNotifications
	{
		CPointerNotifications(DMibOwnActor CServer *_pThis) : mp_pThis(_pThis) {} // C
		void f_Init();
		void f_Repoint(CServer *_pOther);
		DMibOwnActor CServer *mp_pThis = nullptr;
	};
	void fg_Repoint(CServer *&_pServer);
	extern CServer *g_pServer;
	struct CServer : CActor
	{
		CState mp_GlobalState;
		int mp_Count = 0;
		void fp_SaveStateDatabase();
		CNotifications mp_Notifications{*this}; // C: the own actor
		CPointerNotifications mp_PointerNotifications{this}; // C
		CServer *mp_pOther = nullptr;
		void f_MakeForOther()
		{
			CNotifications Other(*mp_pOther); // W: another actor
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_This' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
			CPointerNotifications PointerOther(mp_pOther); // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
		}
	};
	// Calls of the actor's non-const functions and writes of its members through the reference: the actor changes, the
	// member doesn't.
	void CNotifications::f_Init()
	{
		mp_This.mp_GlobalState.f_Init(); // C
		mp_This.fp_SaveStateDatabase(); // C
		mp_This.mp_GlobalState.m_X = 1; // C
		++mp_This.mp_Count; // C
	}
	void CPointerNotifications::f_Init()
	{
		mp_pThis->mp_GlobalState.f_Init(); // C
		mp_pThis->fp_SaveStateDatabase(); // C
		mp_pThis->mp_GlobalState.m_X = 1; // C
		++mp_pThis->mp_Count; // C
	}
	// The pointer itself changed: a store verified, a change that can't be told reported.
	void CPointerNotifications::f_Repoint(CServer *_pOther)
	{
		mp_pThis = g_pServer; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored{{.*}}
		fg_Repoint(mp_pThis); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pThis' is declared to point to the actor its object works for (DMibOwnActor), but is changed here{{.*}}
	}
}
