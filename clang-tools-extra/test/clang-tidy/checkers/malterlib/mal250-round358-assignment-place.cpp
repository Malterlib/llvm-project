// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 358, entries-of finding 1, a regression against the pre-work build
// (round317 snapshot): a glvalue result is the PLACE, not the value. A
// reference bound to the result of a built-in assignment is judged by the
// place the assignment's left side names, never by what was assigned, which
// only a load of the result gives. Every report here is what the round317
// build gives (the reviewer's u2, t24, t25; lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR358U2
{
struct CEntry { int m_Value = 0; };
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_ThroughLocal()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *q = mp_Pool.f_GetFirst();
		CEntry *&r = (mp_Slots["A"] = q);
		co_await fg_Suspend();
		r = nullptr; // writes the map node, freed if f_Remove ran
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
		co_return 0;
	}
	TCFuture<int> f_Direct()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *&r = (mp_Slots["A"] = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Control()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *&r = mp_Slots["A"];
		r = mp_Pool.f_GetFirst();
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	void f_Remove() { mp_Slots.f_Remove("A"); }
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	TCMap<CStr, CEntry *> mp_Slots;
};

}
namespace NR358T24
{
struct CEntry { int m_Value = 0; };
template <class E> struct TCIndex
{
	using value_type = E *;
	E *&f_Get(int);
	E *const &f_Get(int) const;
	bool f_Remove(int);
};
CEntry *fg_Foreign();
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_AnnotatedAssign()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (mp_Index.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value; // W expected: r is the slot in mp_Index
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_AnnotatedPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = mp_Index.f_Get(0);
		co_await fg_Suspend();
		co_return r->m_Value; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_UnannotatedAssign()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (mp_Plain.f_Get(0) = fg_Foreign());
		co_await fg_Suspend();
		co_return r->m_Value; // pre-work baseline
	}
	TCFuture<int> f_UnannotatedAssignEntry()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (mp_Plain.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value; // pre-work baseline 2
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_UnannotatedPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = mp_Plain.f_Get(0);
		co_await fg_Suspend();
		co_return r->m_Value; // pre-work baseline 3
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_AnnotatedAssignForeignNoGuard()
	{
		CEntry *const &r = (mp_Index.f_Get(0) = nullptr);
		co_await fg_Suspend();
		co_return r->m_Value; // W
	}
	TCFuture<int> f_AnnotatedPtr()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const *pp = &(mp_Index.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return (*pp)->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pp' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_AnnotatedMember()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (mp_pCurrent = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value; // ? r is the member slot mp_pCurrent (lives with actor): fresh load => fine
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	void f_Remove() { mp_Index.f_Remove(0); }
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCIndex<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
	TCIndex<CEntry> mp_Plain;
};

}
namespace NR358T25
{
struct CEntry { int m_Value = 0; };
template <class E> struct TCIndex
{
	using value_type = E *;
	E *&f_Get(int);
	E *const &f_Get(int) const;
	bool f_Remove(int);
};
CEntry *fg_Foreign();
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_U1()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (mp_Plain.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U2()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *const &r = (m_pPlain = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U3()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = nullptr;
		CEntry *const &r = (p = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U4()
	{
		CEntry *const &r = (mp_Plain.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U5()
	{
		CEntry *const &r = (mp_Plain.f_Get(0) = nullptr);
		co_await fg_Suspend();
		co_return r->m_Value;
	}
	TCFuture<int> f_U6()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *&r = (mp_Plain.f_Get(0) = mp_Pool.f_GetFirst());
		co_await fg_Suspend();
		co_return r->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U7()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *&r = (mp_Plain.f_Get(0) = nullptr);
		co_await fg_Suspend();
		co_return r->m_Value;
	}
	TCFuture<int> f_U8()
	{
		CEntry *&r = (mp_Map["A"] = nullptr);
		co_await fg_Suspend();
		co_return r->m_Value;
	}
	TCFuture<int> f_U9()
	{
		auto &r = (mp_MapV["A"] = CEntry{});
		co_await fg_Suspend();
		co_return r.m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_U10()
	{
		auto &r = mp_MapV["A"];
		co_await fg_Suspend();
		co_return r.m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	void f_Remove() { mp_Plain.f_Remove(0); mp_Map.f_Remove("A"); mp_MapV.f_Remove("A"); }
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	TCIndex<CEntry> mp_Plain;
	CEntry *m_pPlain = nullptr;
	TCMap<CStr, CEntry *> mp_Map;
	TCMap<CStr, CEntry> mp_MapV;
};

}
