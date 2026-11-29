// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, entries-of finding 1: a slot stays a slot under every
// conversion of its address or of a reference to it (to void *, to char *
// and back, to an integer and back): only an lvalue-to-rvalue load of the
// slot turns it into the entry it holds, never the type of what holds the
// value; a collection annotated DMibActorEntriesOf never gets fewer reports
// than the same code on the unannotated one (each shape is followed by its
// Plain twin on mp_PlainIndex; lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
template <typename T> struct TCIndex
{
	using value_type = T;
	T &operator [] (int);
	T const &operator [] (int) const;
	T &f_Get(int);
	T const &f_Get(int) const;
	void f_Insert(T const &);
	T *mp_pData = nullptr;
};
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_VoidSlot()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		void *pv = &mp_Index[0];
		co_await fg_Suspend();
		co_return (*static_cast<CEntry **>(pv))->m_Value; // W (not reported by bfd9062ece88): the slot's address converted to void *
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_VoidSlotPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		void *pv = &mp_PlainIndex[0];
		co_await fg_Suspend();
		co_return (*static_cast<CEntry **>(pv))->m_Value; // W: the slot's address converted to void *
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_TypedSlot()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **pp = &mp_Index[0];
		co_await fg_Suspend();
		co_return (*pp)->m_Value; // W: the typed address of the slot
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pp' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_TypedSlotPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **pp = &mp_PlainIndex[0];
		co_await fg_Suspend();
		co_return (*pp)->m_Value; // W: the typed address of the slot
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pp' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ConstVoid()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		void const *pv = &mp_Index.f_Get(0);
		co_await fg_Suspend();
		co_return (*static_cast<CEntry *const *>(pv))->m_Value; // W (not reported by bfd9062ece88): to void const *
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ConstVoidPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		void const *pv = &mp_PlainIndex.f_Get(0);
		co_await fg_Suspend();
		co_return (*static_cast<CEntry *const *>(pv))->m_Value; // W: to void const *
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ThroughLocal()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **pp = &mp_Index[0]; void *pv = pp;
		co_await fg_Suspend();
		co_return (*static_cast<CEntry **>(pv))->m_Value; // W: through a typed local
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ThroughLocalPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry **pp = &mp_PlainIndex[0]; void *pv = pp;
		co_await fg_Suspend();
		co_return (*static_cast<CEntry **>(pv))->m_Value; // W: through a typed local
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_Reinterpret()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		char *pc = reinterpret_cast<char *>(&mp_Index[0]);
		co_await fg_Suspend();
		co_return (*reinterpret_cast<CEntry **>(pc))->m_Value; // W: to char * and back
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'pc' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ReinterpretPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		char *pc = reinterpret_cast<char *>(&mp_PlainIndex[0]);
		co_await fg_Suspend();
		co_return (*reinterpret_cast<CEntry **>(pc))->m_Value; // W: to char * and back
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'pc' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_Integer()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		unsigned long long Address = reinterpret_cast<unsigned long long>(&mp_Index[0]);
		co_await fg_Suspend();
		co_return (*reinterpret_cast<CEntry **>(Address))->m_Value; // C: to an integer and back
	}
	TCFuture<int> f_IntegerPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		unsigned long long Address = reinterpret_cast<unsigned long long>(&mp_PlainIndex[0]);
		co_await fg_Suspend();
		co_return (*reinterpret_cast<CEntry **>(Address))->m_Value; // C: to an integer and back
	}
	TCFuture<int> f_ConstSlot()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_Index; void const *pv = &Index[0];
		co_await fg_Suspend();
		co_return (*static_cast<CEntry *const *>(pv))->m_Value; // W (not reported by bfd9062ece88): through a const reference to the collection
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ConstSlotPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_PlainIndex; void const *pv = &Index[0];
		co_await fg_Suspend();
		co_return (*static_cast<CEntry *const *>(pv))->m_Value; // W: through a const reference to the collection
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ConstTyped()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_Index; CEntry *const *pp = &Index[0];
		co_await fg_Suspend();
		co_return (*pp)->m_Value; // W: the typed address through it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pp' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_ConstTypedPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		auto const &Index = mp_PlainIndex; CEntry *const *pp = &Index[0];
		co_await fg_Suspend();
		co_return (*pp)->m_Value; // W: the typed address through it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pp' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	TCFuture<int> f_Loaded()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index[0];
		co_await fg_Suspend();
		co_return p->m_Value; // C: the entry loaded from the slot
	}
	TCFuture<int> f_LoadedPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_PlainIndex[0];
		co_await fg_Suspend();
		co_return p->m_Value; // W: the entry loaded from the slot
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_NoGuard()
	{
		void *pv = &mp_Index[0];
		co_await fg_Suspend();
		co_return (*static_cast<CEntry **>(pv))->m_Value; // W: no guard: the advice names no guard of mp_Pool
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'pv' refers into the data of the actor and is used after a suspension, during which other calls of the actor c{{.*}}
	}
	void f_Grow() { mp_Index.f_Insert(mp_Pool.f_GetFirst()); }
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCIndex<CEntry *> mp_Index;
	TCIndex<CEntry *> mp_PlainIndex;
};
