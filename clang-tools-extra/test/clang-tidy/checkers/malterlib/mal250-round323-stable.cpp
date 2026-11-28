// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 323: stable-members 1-3 and entries-of 3 and 4 on the credit side
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR323
{
	template <typename t_CValue> struct TCVector
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *m_pData;
	};
	template <typename K, typename V> struct TCMap
	{
		V *f_FindEqual(K const &);
		V const *f_FindEqual(K const &) const;
		void f_Clear();
	};
}
struct CItem { int const m_Value = 0; };
struct CHolder
{
	// Stable 1: with several roots the result has only what all have.
	DMibReturnsPart(m_Item) CItem const &f_Pick(DMibReturnsPart() CItem const &_Other) const;
	// Stable 2: a reference member is no part by containment.
	DMibReturnsPart(m_rItem) CItem &f_Ref() const; // misuse, credited nowhere
	CItem const m_Item;
	CItem &m_rItem;
};
// Stable 3: an explicit specialization not declared so itself.
template <typename T> struct TCPart
{
	DMibReturnsPart(m_Item) CItem const &f_Get() const;
	CItem const m_Item;
};
template <> CItem const &TCPart<int>::f_Get() const;

struct CStable : CPhaseActor
{
	TCFuture<int> f_Pick()
	{
		int const &Value = mp_Holder.f_Pick(mp_Items[0]).m_Value;
		co_await fg_Suspend();
		co_return Value; // W an element of a collection that changes
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Value' refers into the data of the actor and is used after a{{.*}}
	}
	TCFuture<int> f_PickStable()
	{
		int const &Value = mp_Holder.f_Pick(mp_Holder.m_Item).m_Value;
		co_await fg_Suspend();
		co_return Value; // C both stable
	}
	TCFuture<int> f_Reference()
	{
		int const &Value = mp_Holder.f_Ref().m_Value;
		co_await fg_Suspend();
		co_return Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Value' refers into the data of the actor and is used after a{{.*}}
	}
	TCFuture<int> f_Specialized()
	{
		int const &Value = mp_Int.f_Get().m_Value;
		int const &Other = mp_Char.f_Get().m_Value;
		co_await fg_Suspend();
		co_return Value + Other; // W specialized: not credited; C the primary template's
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Value' refers into the data of the actor and is used after a{{.*}}
	}

	// Entries-of 3: what an awaited coroutine declared so gives is an entry.
	DMibActorEntriesOf(mp_Map) TCFuture<CItem *> fp_Find();
	TCFuture<int> f_Awaited()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CItem *pItem = co_await fp_Find();
		co_await fg_Suspend();
		co_return pItem->m_Value; // C an entry, under the guard
	}

	CHolder const mp_Holder;
	NR323::TCVector<CItem> mp_Items;
	TCPart<int> const mp_Int;
	TCPart<char> const mp_Char;
	DMibActorEntries(Destroy) NR323::TCMap<int, CItem> mp_Map;
};

// Entries-of 4: choosing between two parameters keeps the guard of Destroy
// a capture of either needs, also of entries never lost.
namespace NR323
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); };
}
struct CChoose : CDistributedAppActor
{
	DMibActorEntries() NR323::TCLinkedList<CItem> mp_Pool;
	auto f_Choose(bool _b, DMibActorEntriesOf(mp_Pool) CItem *_pEntry, DMibActorEntriesOf(mp_Pool) CItem *_pOther)
	{
		return [this, pEntry = _b ? _pEntry : _pOther]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return pEntry->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			};
	}
	auto f_Guarded(bool _b, DMibActorEntriesOf(mp_Pool) CItem *_pEntry, DMibActorEntriesOf(mp_Pool) CItem *_pOther)
	{
		return [this, pEntry = _b ? _pEntry : _pOther]() -> TCFuture<int>
			{
				auto Guard = co_await f_CheckDestroyedOnResume();
				co_await fg_Suspend();
				co_return pEntry->m_Value; // C
			};
	}
};

// Static 2: an iterator, a handle or a view in a static slot says nothing of
// what it points to: a lookup given one that points at changing data isn't
// credited. Both the round 323 snapshot and the current binary report these,
// so they pin the behaviour without showing the earlier miss.
struct CItemIterator { CItem *m_pItem = nullptr; CItem &operator * () const; };
struct CItemHandle { CItem *m_pItem = nullptr; };
struct CItemStrPtr { CItem const *m_pItem = nullptr; };
template <typename K, typename V> struct TCLookup { V const *f_Find(K const &_Key) const; };
inline CItemIterator g_Iterator;
inline CItemHandle g_Handle;
inline CItemStrPtr g_View;
struct CStaticSlots : CPhaseActor
{
	TCFuture<int> f_Iterator()
	{
		CItem const *p = mp_ByIterator.f_Find(g_Iterator);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Handle()
	{
		CItem const *p = mp_ByHandle.f_Find(g_Handle);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_View()
	{
		CItem const *p = mp_ByView.f_Find(g_View);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	void f_Point()
	{
		g_Iterator.m_pItem = &mp_Items[0];
		g_Handle.m_pItem = &mp_Items[0];
		g_View.m_pItem = &mp_Items[0];
	}
	NR323::TCVector<CItem> mp_Items;
	TCLookup<CItemIterator, CItem> const mp_ByIterator;
	TCLookup<CItemHandle, CItem> const mp_ByHandle;
	TCLookup<CItemStrPtr, CItem> const mp_ByView;
};
