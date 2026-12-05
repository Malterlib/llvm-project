// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, entries-of finding 1: the intrusive form is accepted only of a
// collection declared DMibIntrusiveCollection; an owning container of
// copies is a misuse (lines marked // W must warn in one of the two checks,
// // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
namespace NT
{
	// An owning sequence that isn't on the owner lists: it holds copies.
	template <class E> struct TCDeque { E &f_Insert(E const &_Value); E *f_GetFirst() { return fg_ModelResult<E *>(*this); } E const *f_GetFirst() const; void f_Clear(); };
}
namespace NT
{
	template <class E> struct DMibIntrusiveCollection TCLinked { void f_InsertLast(E &_Value); E *f_GetFirst() { return fg_ModelResult<E *>(*this); } E const *f_GetFirst() const; void f_Clear(); };
}
struct CLinked : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCLinked<CEntry> mp_Free; // C declared DMibIntrusiveCollection
	TCFuture<int> f_Use()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
};
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCDeque<CEntry> mp_Copies; // W (not reported by 2548c50cbdb0) not declared DMibIntrusiveCollection
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:50: warning: 'mp_Copies' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive {{.*}}
	NT::TCDeque<CEntry> mp_Plain;
	void f_Fill()
	{
		mp_Copies.f_Insert(*mp_Pool.f_GetFirst()); // C credited nowhere, not verified
		mp_Plain.f_Insert(*mp_Pool.f_GetFirst());
	}
	void f_Drop()
	{
		mp_Copies.f_Clear(); // C
		mp_Plain.f_Clear();
	}
	TCFuture<int> f_Use()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Copies.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 2548c50cbdb0) not credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_UsePlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Plain.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
};
