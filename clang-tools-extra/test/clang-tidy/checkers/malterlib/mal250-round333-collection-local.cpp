// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, entries-of finding 2: the entries-of credit through a local
// pointer to the collection takes the local's value from the one routine of
// the lists (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
namespace NR333
{
	template <typename T> struct TCLinkedList { T &f_InsertLast(); T *f_GetFirst(); };
	template <typename T> struct DMibIntrusiveCollection TCFree { T *f_GetFirst(); T const *f_GetFirst() const; void f_InsertLast(T *_p); };
}
struct CBackend : CPhaseActor
{
	TCFuture<int> f_Reassigned(CBackend *_pOther)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		NR333::TCFree<CEntry> const *pFree = &mp_Free;
		[&] { pFree = &_pOther->mp_Free; }();
		CEntry const *p = pFree->f_GetFirst();
		co_await fg_Connect();
		co_return p->m_Value; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_Kept()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		NR333::TCFree<CEntry> const *pFree = &mp_Free;
		CEntry const *p = pFree->f_GetFirst();
		co_await fg_Connect();
		co_return p->m_Value; // C
	}
	DMibActorEntries(Destroy) NR333::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR333::TCFree<CEntry> mp_Free;
};
