// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, entries-of finding 3: lookupCollection and annotatedCollection
// resolve a local reference through standsFor before following its
// initializer, as every other credit-side name does: a by-copy capture of a
// reference in a mutable lambda is the closure's own pointer, not the
// annotated slot (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
TCFuture<int> fg_Wait();
namespace NR357S { template <typename T> struct DMibIntrusiveCollection TCFree { using value_type = T; T *f_Pop(); void f_InsertLast(T *_p); }; }
struct CApp : CPhaseActor
{
	TCFuture<int> f_Lambda()
	{
		CEntry *&rCurrent = m_pCurrent;
		co_return co_await [this, rCurrent]() mutable -> TCFuture<int>
			{
				auto Guard = co_await f_CheckDestroyedOnResume();
				rCurrent = mp_Plain.f_Pop();
				CEntry *p = rCurrent;
				co_await fg_Wait();
				co_return p->m_Value; // W (not reported by 37a5e3e01ef3): the closure's copy of a reference to an annotated slot isn't credited
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
			}();
	}
	TCFuture<int> f_LambdaControl()
	{
		CEntry *pCurrent = m_pCurrent;
		co_return co_await [this, pCurrent]() mutable -> TCFuture<int>
			{
				auto Guard = co_await f_CheckDestroyedOnResume();
				pCurrent = mp_Plain.f_Pop();
				CEntry *p = pCurrent;
				co_await fg_Wait();
				co_return p->m_Value; // W: control: a copy of the slot's value
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entries only in Destroy,{{.*}}
			}();
	}
	TCFuture<int> f_Direct()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *&rCurrent = m_pCurrent;
		CEntry *p = rCurrent;
		co_await fg_Wait();
		co_return p->m_Value; // C: the reference itself, the annotated slot, credited
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	NR357S::TCFree<CEntry> mp_Plain;
};
