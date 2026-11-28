// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C27, C28 and C22 of DMibStaticStorage: a local reference to a local pointer proves nothing, a static local reference isn't bound to this call's arguments, a pointer slot given by reference is credited only when the slot is static too (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_QueryID; char const *m_pSql; };
static constexpr CDescription gc_A{1, "A"};
inline int g_Value;
CDescription const *fg_Opaque();
namespace NReview
{
	template <class T> struct TCVector
	{
		T const *f_Find(T const &_Fallback) const { return &_Fallback; }
		T &operator [] (int);
		void f_Clear();
	};
	template <class T> struct TCRows { T &operator [] (unsigned long); };
}
// C28: a static local reference, bound once, at the first call.
inline int const &fg_Memo(int const &_First, int const &)
{
	static int const &s_Saved = _First;
	return s_Saved;
}
// Declared to give a part of its second argument (DMibReturnsPart): never
// static storage by that (VERIFY-GRAMMAR E, round 322).
inline int const &fg_Live(int const &, DMibReturnsPart() int const &_Second) { return _Second; }
struct CRow
{
	DMibStaticStorage int *m_p = nullptr;
	int *m_q = nullptr;
};
struct CTest : CActor
{
	// C27: through a reference to the local pointer, which is untracked.
	TCFuture<int> f_RefToLocal()
	{
		CDescription const *p = &gc_A;
		CDescription const *&rp = p;
		p = &mp_Entries[0];
		CDescription const *pUse = rp;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a{{.*}}
	}
	TCFuture<int> f_Direct()
	{
		CDescription const *p = &gc_A;
		p = &mp_Entries[0];
		CDescription const *pUse = p;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a{{.*}}
	}
	TCFuture<int> f_StaticOnly()
	{
		CDescription const *p = &gc_A;
		CDescription const *pUse = p;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // C
	}
	// C28
	TCFuture<int> f_Memo()
	{
		fg_Memo(mp_Changing[0], g_Value);
		int const *p = mp_Frozen.f_Find(fg_Memo(g_Value, mp_Changing[0]));
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_LiveControl()
	{
		int const *p = mp_Frozen.f_Find(fg_Live(g_Value, mp_Changing[0]));
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_StaticFallback()
	{
		int const *p = mp_Frozen.f_Find(fg_Live(mp_Changing[0], g_Value));
		co_await fg_Suspend();
		co_return *p; // W (round 322: what a DMibReturnsPart callee gives is never static; a helper of static data is DMibStaticStorage on its result)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C22: the slot given by reference can be given back, whatever it holds.
	TCFuture<int> f_Slot()
	{
		int *const *pSlot = mp_FrozenPointers.f_Find(mp_Rows[0].m_p);
		co_await fg_Suspend();
		co_return **pSlot; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pSlot' refers into the data of the actor and is used after {{.*}}
	}
	TCFuture<int> f_SlotControl()
	{
		int *const *pSlot = mp_FrozenPointers.f_Find(mp_Rows[0].m_q);
		co_await fg_Suspend();
		co_return **pSlot; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pSlot' refers into the data of the actor and is used after {{.*}}
	}
	TCMap<int, CDescription> mp_Entries;
	NReview::TCVector<int> const mp_Frozen;
	NReview::TCVector<int> mp_Changing;
	NReview::TCVector<int *> const mp_FrozenPointers;
	NReview::TCRows<CRow> mp_Rows;
};
