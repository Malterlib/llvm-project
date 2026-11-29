// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, entries-of finding 1: "loaded from a slot" is decided at the
// load: a pointer loaded from a slot of a collection declared both
// DMibActorEntries and DMibActorEntriesOf(mp_Pool) is an entry of mp_Pool and
// needs its phases, wherever the load is (directly, through a pointer-to-slot
// local, in each arm of a conditional, also a folded one, on a comma's right
// side); the slot itself is kept by the collection's own rules; an element
// reached by iterating isn't credited. Under a Destroy guard, of an mp_Pool
// that loses entries in StopApp, and of one kept by Owner (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Direct(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = *mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return p->m_Value; // W: the direct load
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_PointerLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const *ppSlot = mp_Index.f_FindEqual(1); CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded through a pointer-to-slot local
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_ReferenceLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &rSlot = *mp_Index.f_FindEqual(1); CEntry *p = rSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W: loaded through a reference to the slot
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_Conditional(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = _b ? *mp_Index.f_FindEqual(1) : *mp_Index.f_FindEqual(2);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded in each arm of a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_Folded(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = true ? *mp_Index.f_FindEqual(1) : *mp_Index.f_FindEqual(2);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): of a folded conditional
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_Comma(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = (void(0), *mp_Index.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): on a comma's right side
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_SubscriptLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **ppSlot = &mp_Index[1]; CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded through a pointer to the slot operator[] gives
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in StopApp,{{.*}}
	}
	TCFuture<int> f_BeginLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **ppSlot = mp_Index.begin(); CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): iterating, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Begin(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = *mp_Index.begin();
		co_await fg_Suspend();
		co_return p->m_Value; // W: iterating, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Slot(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const *ppSlot = mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return (*ppSlot)->m_Value; // C: the slot itself, kept by mp_Index's own rules
	}
	TCFuture<int> f_SlotReference(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &rSlot = *mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return rSlot->m_Value; // C: the slot itself, kept by mp_Index's own rules
	}
	DMibActorEntries(StopApp) TCMap<int, CEntry> mp_Pool;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Pool) TCMap<int, CEntry *> mp_Index;
};
struct COwnerApp : CDistributedAppActor
{
	TCFuture<int> f_Direct(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = *mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return p->m_Value; // W: the direct load
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_PointerLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const *ppSlot = mp_Index.f_FindEqual(1); CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded through a pointer-to-slot local
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_ReferenceLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &rSlot = *mp_Index.f_FindEqual(1); CEntry *p = rSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W: loaded through a reference to the slot
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Conditional(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = _b ? *mp_Index.f_FindEqual(1) : *mp_Index.f_FindEqual(2);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded in each arm of a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Folded(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = true ? *mp_Index.f_FindEqual(1) : *mp_Index.f_FindEqual(2);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): of a folded conditional
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Comma(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = (void(0), *mp_Index.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): on a comma's right side
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_SubscriptLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **ppSlot = &mp_Index[1]; CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): loaded through a pointer to the slot operator[] gives
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_BeginLocal(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **ppSlot = mp_Index.begin(); CEntry *p = *ppSlot;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 7a287ed2a9e1): iterating, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Begin(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = *mp_Index.begin();
		co_await fg_Suspend();
		co_return p->m_Value; // W: iterating, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Slot(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const *ppSlot = mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return (*ppSlot)->m_Value; // C: the slot itself, kept by mp_Index's own rules
	}
	TCFuture<int> f_SlotReference(bool _b)
	{
		(void)_b;
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &rSlot = *mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return rSlot->m_Value; // C: the slot itself, kept by mp_Index's own rules
	}
	DMibActorEntries(Owner) TCMap<int, CEntry> mp_Pool;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Pool) TCMap<int, CEntry *> mp_Index;
};
