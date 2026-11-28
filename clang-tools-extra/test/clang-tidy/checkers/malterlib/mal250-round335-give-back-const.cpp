// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, entries-of finding 1: "this argument can't give anything back"
// and "this class is a plain key" are one test; a callable given to an
// accessor can give back whatever it returns (the stability credit on a const declared owner) (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList
	{
		using value_type = E;
		E const *f_GetFirst() const;
		template <class F> E const *f_FindOr(int _Key, F _fDefault) const;
		E const *f_FindOrDefault(int _Key, E const *_pDefault) const;
	};
}
struct COther : CDistributedAppActor
{
	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Items;
};
inline COther *g_pOther;
struct CA : CDistributedAppActor
{
	const NT::TCLinkedList<CEntry> mp_Const;
	TCFuture<int> f_Lambda()
	{
		CEntry const *p = mp_Const.f_FindOr(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); });
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 023bd083b264) another actor's entry
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Control()
	{
		CEntry const *pForeign = g_pOther->mp_Items.f_FindEqual("A");
		CEntry const *p = mp_Const.f_FindOrDefault(1, pForeign);
		co_await fg_Suspend();
		co_return p->m_Value; // W a foreign default
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Plain()
	{
		CEntry const *p = mp_Const.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // C a const declared owner given nothing
	}
};
