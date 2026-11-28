// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 322: stable-members 1, entries-of 4 (the credit's range-for) and 5,
// and the fixed-member test of an entries-of result (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR322
{
	template <typename t_CValue> struct TCVector
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *m_pData;
	};
	template <typename t_CValue> t_CValue const *begin(TCVector<t_CValue> const &_Container);
	template <typename t_CValue> t_CValue const *end(TCVector<t_CValue> const &_Container);
	template <typename t_CValue> struct TCAnnotated
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *m_pData;
	};
	template <typename t_CValue> t_CValue const *begin(DMibReturnsPart() TCAnnotated<t_CValue> const &_Container);
	template <typename t_CValue> t_CValue const *end(DMibReturnsPart() TCAnnotated<t_CValue> const &_Container);
	template <typename K, typename V> struct TCMap
	{
		V *f_FindEqual(K const &);
		V const *f_FindEqual(K const &) const;
		void f_Clear();
	};
}
struct CItem { int const m_Value = 0; DMibSetInConstructor int m_Set = 0; };
template <typename t_CValue> using TCVec = NR322::TCVector<t_CValue>;
CItem &fg_First(DMibReturnsPart() TCVec<CItem> &_Items);

struct CStable : CPhaseActor
{
	DMibReturnsPart() CItem &fp_FirstItem();
	DMibActorEntriesOf(mp_Pool) CItem *fp_Entry(); // of a reference member below

	// Stable 1: a part of what is placed isn't stable through a call.
	TCFuture<int> f_PartOfPlaced()
	{
		int const &Value = fg_First(mp_Items).m_Value;
		int const &Set = fp_FirstItem().m_Set;
		co_await fg_Suspend();
		co_return Value + Set; // W (an element of a collection that changes)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Value' refers into the data of the actor and is used after a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'Set' refers into the data of the actor and is used after a s{{.*}}
	}
	// Entries 4: the credit's range-for, by the begin and end it selects.
	TCFuture<int> f_FreeLoop()
	{
		int const *p = nullptr;
		for (int const &Value : mp_FixedFree)
			p = &Value;
		co_await fg_Suspend();
		co_return *p; // W free begin and end not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_AnnotatedLoop()
	{
		int const *p = nullptr;
		for (int const &Value : mp_FixedAnnotated)
			p = &Value;
		co_await fg_Suspend();
		co_return *p; // C free begin and end declared DMibReturnsPart on the container
	}

	// Entries 5: a pointer to a slot of a collection that both owns entries
	// and holds entries of another is a lookup into it, kept by its rules.
	TCFuture<int> f_Slot()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CItem *const *ppSlot = static_cast<NR322::TCMap<int, CItem *> const &>(mp_Index).f_FindEqual(1);
		co_await fg_Suspend();
		co_return (*ppSlot)->m_Value; // C kept by mp_Index's own rules under the guard
	}

	// The fixed-member test: a reference member is never a stable root.
	TCFuture<int> f_ReferenceMember()
	{
		CItem *pItem = fp_Entry();
		co_await fg_Suspend();
		co_return pItem->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pItem' refers into the data of the actor and is used after a{{.*}}
	}

	TCVec<CItem> mp_Items;
	NR322::TCVector<int> const mp_FixedFree;
	NR322::TCAnnotated<int> const mp_FixedAnnotated;
	DMibActorEntries(Destroy) NR322::TCMap<int, CItem> mp_Map;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Map) NR322::TCMap<int, CItem *> mp_Index;
	DMibActorEntries(Destroy) DMibSetInConstructor NR322::TCMap<int, CItem> &mp_Pool;
};
