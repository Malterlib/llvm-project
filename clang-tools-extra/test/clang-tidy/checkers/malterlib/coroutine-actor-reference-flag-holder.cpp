// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A tested removal flag also covers the entry that holds the flagged entry in a container it owns by value (one step). Marks: T:W wrong code (must stay reported), T:C correct code.
#include "malterlib-actor-phase.h"

using namespace NMib::NStorage;

namespace NHold
{
	// Owning, node-stable, by its name (NodeStableContainers).
	template <typename t_CValue>
	struct TCLinkedList
	{
		t_CValue &f_Insert();
		void f_Remove(t_CValue &_Value);
	};
}

namespace NLinks
{
	// Named like an owning list, but declared intrusive: it links what it is given and owns nothing.
	template <typename t_CValue>
	struct DMibIntrusiveCollection TCLinkedList
	{
		t_CValue &f_Insert();
	};
}

struct CCallback
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
};

struct CTimer;

struct CMid
{
	NHold::TCLinkedList<CCallback> m_Callbacks;
};

struct CTimer
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
	NHold::TCLinkedList<CCallback> m_Callbacks;
	NHold::TCLinkedList<CCallback> *m_pCallbacks;
	NLinks::TCLinkedList<CCallback> m_Links;
	NHold::TCLinkedList<CCallback *> m_Pointers;
	NHold::TCLinkedList<CMid> m_Mids;
};

struct CTimers
{
	CTimer &operator [] (int _Key);
	CTimer *f_FindEqual(int _Key);
	void f_Remove(int _Key);
};

struct CValue
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
};

struct CMap
{
	CValue *f_FindEqual(int _Key);
};

TCFuture<int> fg_Suspend();

struct CApp : CActor
{
	CTimers mp_Timers;
	CMap mp_Items;

	CActorSubscription f_W1ClosureHolder(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_Callbacks.f_Insert();
		return g_ActorSubscription / [this, pTimer = &Timer, pCallback = &Callback, pDestroyed = Callback.m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pTimer->m_Value + pCallback->m_Value; // T:C W1-C1 (the TimerActor form)
			}
		;
	}

	TCFuture<int> f_W1PlainHolder(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_Callbacks.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:C W1-C2 (a plain coroutine)
	}

	TCFuture<int> f_W1PlainPointerHolder(int _Key)
	{
		CTimer *pTimer = mp_Timers.f_FindEqual(_Key);
		CCallback *pCallback = &pTimer->m_Callbacks.f_Insert();
		auto pDestroyed = pCallback->m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return pTimer->m_Value; // T:C W1-C3 (pointers, an arrow step)
	}

	CActorSubscription f_W1RemovedFromHolder(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_Callbacks.f_Insert();
		return g_ActorSubscription / [this, pTimer = &Timer, pCallback = &Callback, pDestroyed = Callback.m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				pTimer->m_Callbacks.f_Remove(*pCallback);
				co_return pTimer->m_Value; // T:C W1-R1 (correct, still reported: the removal withdraws the test)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pTimer' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
	}

	// W1 neighbours: each must stay reported.
	TCFuture<int> f_W1PointerMember(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_pCallbacks->f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N1 (the list is reached through a pointer member: the timer doesn't own it)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1TwoSteps(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Mid = Timer.m_Mids.f_Insert();
		auto &Callback = Mid.m_Callbacks.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N2 (two holder steps: only one is followed)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1Intrusive(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_Links.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N3 (an intrusive list owns nothing)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1PointerElements(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		CCallback *pCallback = Timer.m_Pointers.f_Insert();
		auto pDestroyed = pCallback->m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N4 (the list holds pointers, not the callback)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1OtherHolder(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Other = mp_Timers[_Key + 1];
		auto &Callback = Other.m_Callbacks.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N5 (the flag tells of the other timer)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1HolderChanged(int _Key)
	{
		CTimer *pTimer = mp_Timers.f_FindEqual(_Key);
		auto &Callback = pTimer->m_Callbacks.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		pTimer = mp_Timers.f_FindEqual(_Key + 1);
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return pTimer->m_Value; // T:W W1-N6 (the holder pointer was re-pointed)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pTimer' refers into the data of the actor and is used after a suspens{{.*}}
	}

	TCFuture<int> f_W1FlaggedChanged(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		CCallback *pCallback = &Timer.m_Callbacks.f_Insert();
		pCallback = &mp_Timers[_Key + 1].m_Callbacks.f_Insert();
		auto pDestroyed = pCallback->m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		co_return Timer.m_Value; // T:W W1-N7 (the flagged pointer was re-pointed to another timer's callback)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}

	TCFuture<int> f_W1HolderRemoved(int _Key)
	{
		auto &Timer = mp_Timers[_Key];
		auto &Callback = Timer.m_Callbacks.f_Insert();
		auto pDestroyed = Callback.m_pDestroyed;
		co_await fg_Suspend();
		if (*pDestroyed)
			co_return 0;
		mp_Timers.f_Remove(_Key);
		co_return Timer.m_Value; // T:W W1-N8 (removed after the test)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Timer' refers into the data of the actor and is used after a suspensi{{.*}}
	}
};
