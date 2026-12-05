// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 339, entries-of finding 1: the "can't refer" walk shares the one
// DMibIntrusiveLink exemption of the deep-static walk: a link class is fine
// only as the type of a by-value member or a base; as the argument's own type
// or a template argument it is walked like any class, so it is not a key and
// can give back (lines marked // W must warn in one of the two checks, // C
// must stay clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CNotLink { void *m_pNext = nullptr; };
struct CHasLink { CIntrusiveTestLink m_Link; };
template <typename T> struct TCBox { T m_Value; };
inline CEntry g_Foreign;
inline CNotLink g_NotLink;
inline CHasLink g_HasLink;
namespace NB
{
	template <typename T> struct TCLinkedList
	{
		using value_type = T;
		T &f_InsertLast();
		T *f_GetFirst();
		T *f_EntryOf(CIntrusiveTestLink const &_Link) { return fg_ModelResult<T *>(*this); }
		T *f_EntryOfValue(CIntrusiveTestLink _Link) { return fg_ModelResult<T *>(*this); }
		T *f_EntryOfBox(TCBox<CIntrusiveTestLink> const &_Link) { return fg_ModelResult<T *>(*this); }
		T *f_EntryOfNot(CNotLink const &_Link) { return fg_ModelResult<T *>(*this); }
		T *f_EntryOfHas(CHasLink const &_Link) { return fg_ModelResult<T *>(*this); }
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		T *f_EntryOf(CIntrusiveTestLink const &_Link) const;
		T *f_EntryOfNot(CNotLink const &_Link) const;
	};
}
TCFuture<int> fg_Suspend();
struct CApp : CPhaseActor
{
	void f_Verify()
	{
		mp_pCurrent = mp_Pool.f_EntryOf(g_Foreign.m_TestLink); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Pool.f_EntryOfValue(g_Foreign.m_TestLink); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Pool.f_EntryOfBox(TCBox<CIntrusiveTestLink>()); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Pool.f_EntryOfHas(g_HasLink); // W (redecided after round 342: a key is plain data, a link isn't)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Pool.f_EntryOfNot(g_NotLink); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
	}
	TCFuture<int> f_Credit()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_EntryOf(g_Foreign.m_TestLink);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_CreditControl()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_EntryOfNot(g_NotLink);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibActorEntries(Destroy) NB::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
};
