// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319, S6: an assignment, or a copy made by an initialization, gives
// the variable the whole state of what it is given; the destination keeps
// lookups itself; where flows merge every reaching value counts; a phase that
// starts invalidates each value that needs it; guards are alive at the use.

#include "malterlib-actor-phase.h"

struct CEntry
{
	int m_Value = 0;
};

TCFuture<int> fg_Suspend();
void fg_Save(CEntry **_ppEntry);
CEntry *g_pSaved = nullptr;

struct CCopies : CDistributedAppActor
{
	// Must warn: a copy of what the Owner rule keeps, whose removal only the
	// uses of the variable that looked it up tell.
	TCFuture<int> f_OwnerAssigned()
	{
		auto ID = fg_RandomID(mp_Owned);
		CEntry *p = &mp_Owned[ID];
		CEntry *q = nullptr;
		q = p;
		mp_Owned.f_Remove(ID);
		co_await fg_Suspend();
		co_return q->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}

	TCFuture<int> f_OwnerInitialized()
	{
		auto ID = fg_RandomID(mp_Owned);
		CEntry *p = &mp_Owned[ID];
		CEntry *q = p;
		mp_Owned.f_Remove(ID);
		co_await fg_Suspend();
		co_return q->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}

	// Must warn: a destination whose address is given away, or that is
	// static, doesn't keep what it is given.
	TCFuture<int> f_Escaped()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = &mp_Pool[1];
		CEntry *q = nullptr;
		fg_Save(&q);
		q = p;
		co_await fg_Suspend();
		co_return q->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}

	TCFuture<int> f_Static()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = &mp_Pool[1];
		static CEntry *s_pEntry = nullptr;
		s_pEntry = p;
		co_await fg_Suspend();
		co_return s_pEntry->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 's_pEntry' refers into the data of the actor and is used aft{{.*}}
	}

	// Clean: a copy made of what may be null or a guarded entry keeps what
	// the guard keeps; also each value of a conditional, both guarded.
	TCFuture<int> f_CopyOfMaybe(bool _bFind)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = nullptr;
		if (_bFind)
			p = &mp_Pool[1];
		CEntry *q = p;
		co_await fg_Suspend();
		co_return q ? q->m_Value : 0;
	}

	TCFuture<int> f_ConditionalArms(bool _bFirst)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = nullptr;
		p = _bFirst ? &mp_Pool[1] : &mp_Other[2];
		co_await fg_Suspend();
		co_return p->m_Value;
	}

	// Must warn: a phase that starts invalidates the value that needs it,
	// also where another reaching value is unkept.
	TCFuture<int> f_StartAfterMerge(bool _bOther)
	{
		auto Guard = co_await fp_CheckStoppedOrDestroyedOnResume();
		CEntry *p = &mp_Stopping[1];
		co_await fg_Suspend();
		if (_bOther)
			p = &mp_Plain[1];
		f_StopApp();
		co_return p->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}

	// Must warn: a guard that ends before the use no longer keeps what it
	// kept over the suspension.
	TCFuture<int> f_GuardEnded()
	{
		CEntry *p = &mp_Pool[1];
		{
			auto Guard = co_await f_CheckDestroyedOnResume();
			co_await fg_Suspend();
		}
		co_return p->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}

	// Clean: the guard alive at the use.
	TCFuture<int> f_GuardAlive()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = &mp_Pool[1];
		co_await fg_Suspend();
		co_return p->m_Value;
	}

	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Owned;
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Other;
	DMibActorEntries(Destroy, StopApp) TCMap<int, CEntry> mp_Stopping;
	TCMap<int, CEntry> mp_Plain;
};
