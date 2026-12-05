// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A tested removal flag also covers a closure's own copies of the flag and the data. Marks: T:W wrong code (must stay reported), T:C correct code.
#include "malterlib-actor-phase.h"

using namespace NMib::NStorage;

namespace NHold
{
	// Owning, node-stable, by its name (NodeStableContainers).
	template <typename t_CValue>
	struct TCLinkedList
	{
		t_CValue &f_Insert();
		void f_Remove(t_CValue &_Value);
	};
}

namespace NLinks
{
	// Named like an owning list, but declared intrusive: it links what it is given and owns nothing.
	template <typename t_CValue>
	struct DMibIntrusiveCollection TCLinkedList
	{
		t_CValue &f_Insert();
	};
}

struct CCallback
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
};

struct CTimer;

struct CMid
{
	NHold::TCLinkedList<CCallback> m_Callbacks;
};

struct CTimer
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
	NHold::TCLinkedList<CCallback> m_Callbacks;
	NHold::TCLinkedList<CCallback> *m_pCallbacks;
	NLinks::TCLinkedList<CCallback> m_Links;
	NHold::TCLinkedList<CCallback *> m_Pointers;
	NHold::TCLinkedList<CMid> m_Mids;
};

struct CTimers
{
	CTimer &operator [] (int _Key);
	CTimer *f_FindEqual(int _Key);
	void f_Remove(int _Key);
};

struct CValue
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
};

struct CMap
{
	CValue *f_FindEqual(int _Key);
};

TCFuture<int> fg_Suspend();

struct CApp : CActor
{
	CTimers mp_Timers;
	CMap mp_Items;

	void f_W2OwnCopy(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:C W2-C1 (the ChangeNotificationActor form)
			}
		;
		pEntry = nullptr;
	}

	void f_W2OwnInitCopy(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pCopy = pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pCopy->m_Value; // T:C W2-C2 (an init capture of it)
			}
		;
		pEntry = nullptr;
	}

	void f_W2ByReference(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, &pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:W W2-N1 (by reference: it sees the outer change)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
		pEntry = mp_Items.f_FindEqual(_Key + 1);
	}

	void f_W2ReferenceInit(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, &rpEntry = pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return rpEntry->m_Value; // T:W W2-N2 (a reference init capture: a stated limit, silent with and without this widening; the closure fix does not follow a reference init capture of a local that is no lookup itself)
			}
		;
		pEntry = mp_Items.f_FindEqual(_Key + 1);
	}

	void f_W2FlagCopiedBefore(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		auto pDestroyed = pEntry->m_pDestroyed;
		pEntry = mp_Items.f_FindEqual(_Key + 1);
		g_Dispatch / [this, pEntry, pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:W W2-N3 (the flag is of the entry before the re-pointing)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
	}

	void f_W2Mutable(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pEntry, pOther = mp_Items.f_FindEqual(_Key + 1), pDestroyed = pEntry->m_pDestroyed]() mutable -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				pEntry = pOther;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pOther' refers into the data of the actor and is used after a suspens{{.*}}
				co_return pEntry->m_Value; // T:W W2-N4 (a mutable closure re-points its own copy)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
		pEntry = nullptr;
	}

	void f_W2FlagSlot(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pEntry, ppDestroyed = &pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (**ppDestroyed)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'ppDestroyed' refers into the data of the actor and is used after a su{{.*}}
					co_return 0;
				co_return pEntry->m_Value; // T:W W2-N5 (a pointer to the flag's slot in the entry, gone with it)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
		pEntry = nullptr;
	}

	void f_W2SavedEarlier(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		auto *pSaved = pEntry;
		pEntry = mp_Items.f_FindEqual(_Key + 1);
		g_Dispatch / [this, pSaved, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pSaved->m_Value; // T:W W2-N6 (the flag is of the other entry)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pSaved' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
	}

	void f_W2OtherCapture(int _Key)
	{
		auto *pEntry = mp_Items.f_FindEqual(_Key);
		auto *pOther = mp_Items.f_FindEqual(_Key + 1);
		g_Dispatch / [this, pOther, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pOther->m_Value; // T:W W2-N7 (the flag is of another captured entry)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pOther' refers into the data of the actor and is used after a suspens{{.*}}
			}
		;
		pEntry = nullptr;
	}
};
