// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C01-C14 of DMibActorEntriesOf: a copy's guards follow its source, a loaded slot of an index declared both ways, an assignment in a lambda called in place, a later assignment of an annotated parameter, another actor named _pThis, a conditional that keeps what it held, a pool of a base that isn't an actor, a pointer member of a holder, a misused collection, a part of the entry an annotated member points to, an annotated operator, a capture of a copy (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; int m_Client = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast(); };
	template <class E> struct DMibIntrusiveCollection TCFree { E *f_Pop(); void f_InsertLast(E *_p); };
	template <class E> struct TCIndex
	{
		using value_type = E *;
		E *&f_Get(int);
		E *f_Value(int);
		E *f_Or(E *_pFallback) const { return _pFallback; }
	};
}
struct CEntries : CDistributedAppActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntries(Destroy, StopApp) NT::TCLinkedList<CEntry> mp_Stopping;
	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Owned;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Stopping) NT::TCIndex<CEntry> mp_Both;
	DMibActorEntriesOf(mp_Stopping) NT::TCIndex<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) NT::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
	CEntry const mp_Stable{};
	// C01: a cast or an offset of a guarded pointer takes its whole state.
	TCFuture<int> f_CastThenStart(bool _bStopping)
	{
		auto Guard = co_await fp_CheckStoppedOrDestroyedOnResume();
		auto *p = mp_Pool.f_GetFirst();
		if (_bStopping)
			p = mp_Stopping.f_GetFirst();
		co_await fg_Suspend();
		CEntry const *q = static_cast<CEntry const *>(p);
		f_StopApp();
		co_return q->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_CastGuarded()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto *p = mp_Pool.f_GetFirst();
		CEntry const *q = static_cast<CEntry const *>(p);
		co_await fg_Suspend();
		co_return q->m_Value; // C
	}
	TCFuture<int> f_OffsetAfterRemove()
	{
		auto ID = fg_RandomID(mp_Owned);
		auto *p = &mp_Owned[ID];
		mp_Owned.f_Remove(ID);
		CEntry *q = nullptr;
		q = p + 0;
		co_await fg_Suspend();
		co_return q->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}
	// C02: a chained or assigned copy follows its source's guards.
	TCFuture<int> f_Chained()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = nullptr;
		CEntry *q = nullptr;
		p = q = mp_Free.f_Pop();
		co_await fg_Suspend();
		co_return p->m_Value + q->m_Value; // C
	}
	TCFuture<int> f_AssignedMember()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *q = nullptr;
		q = mp_Free.f_Pop();
		int *p = &q->m_Client;
		co_await fg_Suspend();
		co_return *p; // C
	}
	// C04: a pointer loaded from a slot of a doubly annotated index.
	TCFuture<int> f_LoadedSlot()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto &Slot = mp_Both.f_Get(0);
		CEntry *p = Slot;
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Fallback()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto *p = mp_Both.f_Or(&mp_Stopping.f_InsertLast());
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C12: an entry loaded through a local slot reference is an entry.
	TCFuture<int> f_SlotReference()
	{
		auto Guard = co_await fp_CheckStoppedOrDestroyedOnResume();
		auto &Slot = mp_Index.f_Get(0);
		CEntry *p = Slot;
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	// C05: an assignment in a lambda called in place records what it needs.
	TCFuture<int> f_LambdaAssigns()
	{
		auto Guard = co_await fp_CheckStoppedOrDestroyedOnResume();
		CEntry *p = nullptr;
		co_await fg_Suspend();
		[&] { p = mp_Stopping.f_GetFirst(); }();
		f_StopApp();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C06: a later assignment doesn't reach an earlier use.
	TCFuture<int> f_AssignedAfter(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		co_await fg_Suspend();
		int Value = _pEntry->m_Value; // C
		_pEntry = nullptr;
		co_return Value;
	}
	// C07: another actor named like this one's.
	TCFuture<int> f_OtherThis(CEntries *_pThis)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto *p = _pThis->mp_Free.f_Pop();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C08: both arms of a conditional from what it held.
	TCFuture<int> f_KeepsOld(bool _b)
	{
		CEntry const *p = mp_Owned.f_FindEqual("A");
		p = _b ? &mp_Stable : p;
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C13: a part of the entry an annotated pointer member points to.
	TCFuture<int> f_MemberOfCurrent()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_pCurrent->m_Value;
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_DerefCurrent()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry &Entry = *mp_pCurrent;
		co_await fg_Suspend();
		co_return Entry.m_Value; // C
	}
	// C14: an annotated result of an operator.
	DMibActorEntriesOf(mp_Pool) CEntry *operator () ();
	TCFuture<int> f_Operator()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto *p = (*this)();
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	// C03: a capture of a copy of an annotated parameter needs Destroy.
	auto f_AliasCapture(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		auto *pAlias = _pEntry;
		return [this, pEntry = pAlias]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return pEntry->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			};
	}
	auto f_CommaCapture(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		return [this, pEntry = (void(0), _pEntry)]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return pEntry->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			};
	}
};
// C09: a pool inherited from a base that isn't an actor.
struct CStore { DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool; };
struct CInherits : CPhaseActor, CStore
{
	TCFuture<int> f_Unguarded(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		co_await fg_Suspend();
		co_return _pEntry->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_pEntry' refers into the data of the actor and is used afte{{.*}}
	}
	TCFuture<int> f_UnguardedCopy(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		auto *pEntry = _pEntry;
		co_await fg_Suspend();
		co_return pEntry->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_Guarded(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		co_await fg_Suspend();
		co_return _pEntry->m_Value; // C
	}
};
// C10: an annotated pointer member of a holder that isn't an actor.
struct CState
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CHolds : CPhaseActor
{
	TCFuture<int> f_Unguarded()
	{
		CEntry *p = mp_State.m_pCurrent;
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Guarded()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_State.m_pCurrent;
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	CState mp_State;
};
// C11: a misused annotation on a collection that owns its elements.
struct CMisused : CPhaseActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCLinkedList<CEntry> mp_Copy;
	TCFuture<int> f_FromCopy()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto *p = &mp_Copy.f_InsertLast();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
};
