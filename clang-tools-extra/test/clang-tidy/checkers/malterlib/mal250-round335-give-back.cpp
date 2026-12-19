// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, entries-of finding 1: "this argument can't give anything back"
// and "this class is a plain key" are one test; a callable given to an
// accessor can give back whatever it returns (the index accessor, mp_Pool.f_FindOr) (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList
	{
		using value_type = E;
		E *f_GetFirst();
		template <class F> E *f_FindOr(int _Key, F _fDefault);
	};
	template <class E> struct TCIndex
	{
		using value_type = E *;
		template <class F> E *f_GetOr(int _Key, F _fDefault) const;
		E *f_GetOrDefault(int _Key, E *_pDefault) const;
	};
}
struct COther : CDistributedAppActor
{
	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Items;
};
inline COther *g_pOther;
struct CA : CDistributedAppActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCIndex<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;

	void f_Set()
	{
		mp_pCurrent = mp_Pool.f_FindOr(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); }); // W (not reported by 023bd083b264) foreign
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_FindOr' is called on it here, which the lists don't say keeps its entries (names rule N1a)
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Index.f_GetOr(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); }); // W (not reported by 023bd083b264) foreign
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		CEntry *pForeign = g_pOther->mp_Items.f_FindEqual("A");
		mp_pCurrent = mp_Index.f_GetOrDefault(1, pForeign); // control: reported
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
	}
	TCFuture<int> f_UseIndex()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_GetOr(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); });
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 023bd083b264) another actor's entry, erased meanwhile
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_UseIndexControl()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *pForeign = g_pOther->mp_Items.f_FindEqual("A");
		CEntry *p = mp_Index.f_GetOrDefault(1, pForeign);
		co_await fg_Suspend();
		co_return p->m_Value; // W a foreign default
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_UseCurrent()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_pCurrent;
		co_await fg_Suspend();
		co_return p->m_Value; // C what is put in mp_pCurrent is verified where it is put
	}
};
