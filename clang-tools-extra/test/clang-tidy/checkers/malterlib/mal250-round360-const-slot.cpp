// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, entries-of finding 1: a const member function of an annotated
// collection that gives a SLOT (`T *&`) gives a slot like a non-const
// accessor; what is done through it is judged by the slot rule (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast(); };
	template <class E> struct TCIndex
	{
		using value_type = E *;
		E *&f_Get(int);
		E *&f_Shallow(int) const;
		E *f_Peek(int) const;
	};
}
struct CEntries : CPhaseActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCIndex<CEntry> mp_Index;
	void f_Write()
	{
		mp_Index.f_Get(0) = &g_Foreign; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		mp_Index.f_Shallow(0) = &g_Foreign; // W (not reported by c394e821a4bb): a foreign pointer through a const accessor's slot
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is give{{.*}}
		CEntry *&r = mp_Index.f_Shallow(1); // W (not reported by c394e821a4bb): a non-const view of the slot, written below
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		r = &g_Foreign;
		(void)mp_Index.f_Peek(0); // C: a const accessor that gives `T *` by value
	}
	TCFuture<int> f_Read()
	{
		auto G = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_Shallow(0);
		co_await fg_Suspend();
		co_return p->m_Value;
	}
};
