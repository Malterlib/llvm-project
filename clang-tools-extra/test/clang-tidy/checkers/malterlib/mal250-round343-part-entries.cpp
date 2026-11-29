// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 343, entries-of finding 1: DMibReturnsPart gives the "never changes"
// credit only. Called on an object merely kept alive (an entry kept by a
// phase guard), its result gets no credit and is judged like any lookup into
// that object: the part may be an element of an owner inside it, which can
// change while the object stays (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry
{
	DMibReturnsPart() int *f_Part() { return &m_Values[0]; }
	// A getter of a by-value member's address: credited before this work by
	// reading its body; a containment-only form of the annotation would be
	// needed to credit it (recorded for the user).
	DMibReturnsPart() int *f_ValuePart() { return &m_Value; }
	int *f_ValuePlain() { return &m_Value; }
	int m_Value = 0;
	TCVector<int> m_Values;
	CIntrusiveTestLink m_TestLink;
};
namespace NR343
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		TCFree(TCFree const &) = delete;
		TCFree &operator=(TCFree const &) = delete;
		using value_type = T;
		T *f_GetFirst();
		T const *f_GetFirst() const;
		void f_InsertLast(T *_p);
	};
}
struct CApp : CDistributedAppActor
{
	DMibReturnsPart(mp_Pool) int *f_Inner() { return &mp_Pool.f_GetFirst()->m_Values[0]; }
	DMibReturnsPart(mp_Pool) int *f_InnerValue() { return &mp_Pool.f_GetFirst()->m_Value; }
	TCFuture<int> f_FreeDirect()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_Free.f_GetFirst()->m_Values[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_FreeThrough()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = mp_Free.f_GetFirst()->f_Part();
		co_await fg_Suspend();
		co_return *p; // W (not reported by cc714de033be)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_PoolThrough()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = mp_Pool.f_GetFirst()->f_Part();
		co_await fg_Suspend();
		co_return *p; // W (not reported by cc714de033be)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_PoolDirect()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_Pool.f_GetFirst()->m_Values[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_MemberForm()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = f_Inner();
		co_await fg_Suspend();
		co_return *p; // W (not reported by cc714de033be)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_ValueGetters()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = mp_Free.f_GetFirst()->f_ValuePart();
		int *q = f_InnerValue();
		int *r = mp_Free.f_GetFirst()->f_ValuePlain();
		int *s = &mp_Free.f_GetFirst()->m_Value;
		int *t = mp_Pool.f_GetFirst()->f_ValuePart();
		int *u = mp_Pool.f_GetFirst()->f_ValuePlain();
		co_await fg_Suspend();
		co_return *p + *q + *r + *s + *t + *u; // W p, q, t (not reported by cc714de033be): no containment-only credit; r: a DMibActorEntriesOf entry's credit never reads a body (round 325); C s, u by its body
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'q' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:24: warning: 'r' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:34: warning: 't' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR343::TCFree<CEntry> mp_Free;
};
