// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, entries-of finding 2: what never gives an entry, iterating (by
// begin / end and their forms, and by an iterator result), is decided before
// the collection's form, so an intrusive collection with `T *begin()` tells
// it as a collection of pointers does: a range-for over the annotated
// collection gets the same report as over the unannotated twin (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NC
{
	template <typename T> struct DMibIntrusiveCollection TCList
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		T *begin();
		T *end();
		struct CLink *m_pFirst = nullptr;
	};
}
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Loop()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int Sum = 0;
		for (CEntry Entry : mp_Free) // W (not reported by d30e1c652e01): as the unannotated twin
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: the loop goes on over the data of the actor after a suspension, during which other calls of the actor can chan{{.*}}
		{
			co_await fg_Suspend();
			Sum += Entry.m_Value;
		}
		co_return Sum;
	}
	TCFuture<int> f_LoopPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int Sum = 0;
		for (CEntry Entry : mp_Plain) // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: the loop goes on over the data of the actor after a suspension, during which other calls of the actor can chan{{.*}}
		{
			co_await fg_Suspend();
			Sum += Entry.m_Value;
		}
		co_return Sum;
	}
	TCFuture<int> f_Pop()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_Pop();
		co_await fg_Suspend();
		co_return p->m_Value; // C an accessor's entry, by mp_Pool's phases
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NC::TCList<CEntry> mp_Free;
	NC::TCList<CEntry> mp_Plain;
};
