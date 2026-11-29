// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348, entries-of finding 1: a pointer loaded from a slot of a
// collection that is both DMibActorEntries and DMibActorEntriesOf(Member) is
// an entry of Member and needs Member's phases, however the slot was reached
// (operator[], `*` on a pointer-to-slot accessor result); an element
// reached by iterating isn't credited (round 341's limit) and is reported
// after a suspension (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Subscript()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index[1];
		co_await fg_Suspend();
		co_return p->m_Value; // W mp_Pool loses entries in Destroy and StopApp
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entr{{.*}}
	}
	TCFuture<int> f_Star()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_Index;
		CEntry *p = *Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 5714b1ede0bb): by mp_Pool's phases
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entr{{.*}}
	}
	TCFuture<int> f_Iterated()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		for (CEntry *p : mp_Index)
		{
			co_await fg_Suspend();
			co_return p->m_Value; // W (not reported by 5714b1ede0bb): iterated, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
		}
		co_return 0;
	}
	TCFuture<int> f_StarPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_Plain;
		CEntry *p = *Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibActorEntries(Destroy, StopApp) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Pool) NMib::NContainer::TCMap<int, CEntry *> mp_Index;
	NMib::NContainer::TCMap<int, CEntry *> mp_Plain;
};
