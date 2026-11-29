// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, entries-of finding 2: the creditable-step test runs for EVERY
// kind of step on the path to the annotated declaration, a by-value member
// and a pointer or owner member that is dereferenced: none through a
// `mutable` member or a member of a union (lines marked // W must warn, //
// C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
inline CEntry g_Foreign;
template <typename t_CType> struct TCUniquePointer {
  TCUniquePointer();
  TCUniquePointer(TCUniquePointer const &) = delete;
  TCUniquePointer(TCUniquePointer &&_Other);
  ~TCUniquePointer();
  t_CType *operator->() const { return m_pValue; }
  t_CType *m_pValue;
};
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
	union U { U(); ~U(); TCUniquePointer<CState> mp_pState; TCUniquePointer<CRaw> mp_pRaw; } mp_U;
	union V { V(); ~V(); CState mp_State; CRaw mp_Raw; } mp_V;
	TCFuture<int> f_UnionOwner()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		mp_U.mp_pRaw->mp_pCur = &g_Foreign;
		CEntry *p = mp_U.mp_pState->mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 69332a8f6a53): through a member of a union that is dereferenced
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_UnionByValue()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		mp_V.mp_Raw.mp_pCur = &g_Foreign;
		CEntry *p = mp_V.mp_State.mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // W control: a by-value union step (round 360)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	mutable TCUniquePointer<CState> mp_pMutable;
	TCUniquePointer<CState> mp_pOwned;
	TCFuture<int> f_MutableOwner()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_pMutable->mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 69332a8f6a53): through a mutable owner that is dereferenced
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Owner()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_pOwned->mp_pCur;
		co_await fg_Suspend();
		co_return p->m_Value; // C: through an owner member that is dereferenced, credited
	}
};
