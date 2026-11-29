// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, entries-of finding 2: the entries-of credit's object path takes
// every step TO the annotated declaration by the one creditable-step test
// (round 336): none through a `mutable` member or a member of a union (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
inline CEntry g_Foreign;
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast(); };
}
struct CState
{
	CState();
	CState(CState const &) = delete;
	CState &operator = (CState const &) = delete;
	~CState();
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
};
struct CRaw
{
	NT::TCLinkedList<CEntry> mp_Pool;
	CEntry *mp_pCur = nullptr;
};
struct CEntries : CPhaseActor
{
	union U { U(); ~U(); CState mp_State; CRaw mp_Raw; } mp_U;
	mutable CState mp_Mutable;
	TCFuture<int> f_Union()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		mp_U.mp_Raw.mp_pCur = &g_Foreign;
		CEntry *p = mp_U.mp_State.mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by c394e821a4bb): a union pun, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Mutable()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Mutable.mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by c394e821a4bb): through a mutable holder, not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_UnionPool()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_U.mp_State.mp_Pool.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // C: the pre-work credit of an entry of a guarded collection, not the entries-of credit, unchanged
	}
	void f_Verify()
	{
		mp_U.mp_State.mp_pCur = mp_U.mp_State.mp_Pool.f_GetFirst();
	}
};
