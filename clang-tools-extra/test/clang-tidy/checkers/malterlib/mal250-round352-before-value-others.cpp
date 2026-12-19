// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, static-storage finding 1, the other consumers: an annotated
// declaration read before it has its value is credited nowhere, judged as
// the same declaration unannotated: given to a coroutine's DMibStaticStorage
// parameter (the verification; coroutine-reference-parameter credits a
// coroutine's own parameters, declarations that have their values at
// entry, so the rule doesn't arise there), and a DMibActorEntriesOf pointer
// member read in an earlier member's initializer and held across a
// suspension (coroutine-actor-reference); each next to its unannotated twin,
// which gets the same report (lines marked // W must warn in one of the
// checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_Id = 0; };
inline CDescription g_D;
TCFuture<int> fg_CoStatic(DMibStaticStorage CDescription const *_p);
struct CStaticLater
{
	CStaticLater() : m_Future(fg_CoStatic(m_pLater)) {} // W annotated, read before its value: judged as the unannotated twin
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	TCFuture<int> m_Future;
	DMibStaticStorage CDescription const *m_pLater = &g_D;
};
struct CStaticLaterPlain
{
	CStaticLaterPlain() : m_Future(fg_CoStatic(m_pLater)) {} // W the unannotated twin
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	TCFuture<int> m_Future;
	CDescription const *m_pLater = &g_D;
};
struct CStaticEarlier
{
	CStaticEarlier() : m_Future(fg_CoStatic(m_pEarlier)) {} // C with its value
	DMibStaticStorage CDescription const *m_pEarlier = &g_D;
	TCFuture<int> m_Future;
};
struct CEntry { int m_Value = 0; };
using CTask = NMib::NFunction::TCFunction<TCFuture<int> ()>;
struct CApp : CDistributedAppActor
{
	CApp()
		: m_fTask
		(
			[this, p = m_pCurrent]() -> TCFuture<int>
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:5: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
			{
				auto Guard = co_await f_CheckDestroyedOnResume();
				co_await fg_Suspend();
				co_return p->m_Value; // C as the unannotated twin: not credited, a pointer held, not a lookup
			}
		)
	{
	}
	TCFuture<int> f_Unguarded()
	{
		CEntry *p = m_pCurrent;
		co_await fg_Suspend();
		co_return p->m_Value; // W an entry of mp_Pool, with its value, unguarded
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in Destroy,{{.*}}
	}
	CTask m_fTask;
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = mp_Pool.f_GetFirst();
};
struct CAppPlain : CDistributedAppActor
{
	CAppPlain()
		: m_fTask
		(
			[this, p = m_pCurrent]() -> TCFuture<int>
			{
				auto Guard = co_await f_CheckDestroyedOnResume();
				co_await fg_Suspend();
				co_return p->m_Value; // C the unannotated twin
			}
		)
	{
	}
	CTask m_fTask;
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	CEntry *m_pCurrent = mp_Pool.f_GetFirst();
};
