// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// MAL-250 (a): an entry popped from an intrusive free list of entries that a
// node-stable list member owns, used after a suspension under a destroy guard.
// Modeled on CPostgresDatabaseBackendActor::fp_CheckoutConnection.

#include "malterlib-actor-phase.h"

namespace NMal250
{
	// Owns the entries; they stay where they are.
	template <typename t_CValue>
	struct TCLinkedList
	{
		t_CValue &f_InsertLast();
		unsigned f_GetLen() const;
		t_CValue *f_GetFirst();
		void f_Clear();
	};

	// An intrusive list through a link member of the entries: owns nothing.
	template <typename t_CValue>
	struct TCIntrusiveList
	{
		t_CValue *f_Pop();
		void f_InsertLast(t_CValue *_pValue);
		void f_InsertFirst(t_CValue *_pValue);
		bool f_IsEmpty() const;
	};
}

struct CPoolEntry
{ CIntrusiveTestLink m_TestLink; // the intrusive form needs a link (round 327)
	void *m_FreeLink[2] = {};
	int m_Client = 0;
	bool m_bConnected = false;
};

TCFuture<int> fg_Connect();

// No annotation.
struct CPoolPlain : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		if (!pEntry)
			pEntry = &mp_Pool.f_InsertLast();
		co_await fg_Connect();
		pEntry->m_bConnected = true;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
		co_return pEntry->m_Client;
	}

	TCFuture<int> f_CheckoutPopOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_CheckoutInsertOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = &mp_Pool.f_InsertLast();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// DMibActorEntries(Destroy) on the pool.
struct CPoolDestroy : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		if (!pEntry)
			pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		pEntry->m_bConnected = true;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
		co_return pEntry->m_Client;
	}

	TCFuture<int> f_CheckoutPopOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_CheckoutInsertOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	DMibActorEntries(Destroy) NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// DMibActorEntries() on the pool.
struct CPoolForever : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		if (!pEntry)
			pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		pEntry->m_bConnected = true;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
		co_return pEntry->m_Client;
	}

	TCFuture<int> f_CheckoutPopOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_CheckoutInsertOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	DMibActorEntries() NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// DMibActorEntries(Destroy) on the free list.
struct CFreeDestroy : CPhaseActor
{
	TCFuture<int> f_CheckoutPopOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_FreeEntries' is declared to lose entries only in Destroy{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntries(Destroy) NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// DMibActorEntries() on the free list.
struct CFreeForever : CPhaseActor
{
	TCFuture<int> f_CheckoutPopOnly()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_FreeEntries' is declared to never lose entries, but is c{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntries() NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// Both annotated (Destroy).
struct CBothDestroy : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_FreeEntries.f_Pop();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_FreeEntries' is declared to lose entries only in Destroy{{.*}}
		if (!pEntry)
			pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		pEntry->m_bConnected = true;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
		co_return pEntry->m_Client;
	}

	DMibActorEntries(Destroy) NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntries(Destroy) NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// The shape of the real code: declared null, assigned in a loop.
struct CRealShape : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = nullptr;
		for (;;)
		{
			pEntry = mp_FreeEntries.f_Pop();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: 'mp_FreeEntries' is declared to lose entries only in Destroy{{.*}}
			if (!pEntry)
				pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
			break;
		}
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// Only assigned an entry of the annotated pool, never popped.
	TCFuture<int> f_InsertAssigned()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = nullptr;
		pEntry = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	DMibActorEntries(Destroy) NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntries(Destroy) NMal250::TCIntrusiveList<CPoolEntry> mp_FreeEntries;
};

// The real code exactly (CPostgresDatabaseBackendActor::fp_CheckoutConnection
// in Malterlib7 mal-166 0606478): the free list is an intrusive TCDLinkList,
// the loop waits on a list of promises and starts over, the entry's client is
// called through an actor call, and the first use after a suspension is in the
// branch where connecting failed.
namespace NMal250
{
	template <typename t_CData, typename t_CTranslator>
	struct DMibIntrusiveCollection TCDLinkList
	{
		t_CData *f_Pop();
		void f_InsertFirst(t_CData *_pData);
		void f_InsertLast(t_CData *_pData);
		bool f_IsEmpty() const;
	};

	struct CPromise
	{
		TCFuture<int> f_Future();
		void f_SetResult();
	};
}

struct CClientActor : CActor
{
	TCFuture<int> f_Connect(int _Settings);
};

struct CRealPoolEntry
{ CIntrusiveTestLink m_TestLink; // the intrusive form needs a link (round 327)
	struct CFreeLinkTranslator;
	void *m_FreeLink[2] = {};
	TCActor<CClientActor> m_Client;
	TCMap<int, int> m_PreparedSelectCache;
	bool m_bConnected = false;
};

struct CRealBackend : CPhaseActor
{
	TCFuture<int> fp_CheckoutConnection()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		if (mp_ConnectionPoolSize == 0)
			co_return 0;

		CRealPoolEntry *pEntry = nullptr;

		for (;;)
		{
			pEntry = mp_FreeConnectionPoolEntries.f_Pop();
			if (!pEntry)
			{
				if (mp_ConnectionPool.f_GetLen() >= mp_ConnectionPoolSize)
				{
					co_await mp_ConnectionPoolWaiters.f_InsertLast().f_Future();

					continue;
				}

				pEntry = &mp_ConnectionPool.f_InsertLast();
			}

			if (!pEntry->m_bConnected)
			{
				auto ConnectResult = co_await pEntry->m_Client(&CClientActor::f_Connect, mp_Settings).f_Wrap();
				if (!ConnectResult)
				{
					pEntry->m_bConnected = false;
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
					pEntry->m_PreparedSelectCache.f_Clear();
					co_await fg_Connect();
					mp_FreeConnectionPoolEntries.f_InsertLast(pEntry);

					co_return 0;
				}

				pEntry->m_bConnected = true;
			}

			break;
		}

		co_return pEntry->m_bConnected ? 1 : 0;
	}

	int mp_Settings = 0;
	unsigned mp_ConnectionPoolSize = 4;
	NMal250::TCLinkedList<CRealPoolEntry> mp_ConnectionPool;
	NMal250::TCDLinkList<CRealPoolEntry, CRealPoolEntry::CFreeLinkTranslator> mp_FreeConnectionPoolEntries;
	NMal250::TCLinkedList<NMal250::CPromise> mp_ConnectionPoolWaiters;
};

// The same with the annotation the pool's comment states ("Entries stay until
// the actor is destroyed").
struct CRealBackendAnnotated : CPhaseActor
{
	TCFuture<int> fp_CheckoutConnection()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		if (mp_ConnectionPoolSize == 0)
			co_return 0;

		CRealPoolEntry *pEntry = nullptr;

		for (;;)
		{
			pEntry = mp_FreeConnectionPoolEntries.f_Pop();
			if (!pEntry)
			{
				if (mp_ConnectionPool.f_GetLen() >= mp_ConnectionPoolSize)
				{
					co_await mp_ConnectionPoolWaiters.f_InsertLast().f_Future();

					continue;
				}

				pEntry = &mp_ConnectionPool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'mp_ConnectionPool' is given away here, to 'f_InsertLast', w{{.*}}
			}

			if (!pEntry->m_bConnected)
			{
				auto ConnectResult = co_await pEntry->m_Client(&CClientActor::f_Connect, mp_Settings).f_Wrap();
				if (!ConnectResult)
				{
					pEntry->m_bConnected = false;
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
					pEntry->m_PreparedSelectCache.f_Clear();
					co_await fg_Connect();
					mp_FreeConnectionPoolEntries.f_InsertLast(pEntry);

					co_return 0;
				}

				pEntry->m_bConnected = true;
			}

			break;
		}

		co_return pEntry->m_bConnected ? 1 : 0;
	}

	int mp_Settings = 0;
	unsigned mp_ConnectionPoolSize = 4;
	DMibActorEntries(Destroy) NMal250::TCLinkedList<CRealPoolEntry> mp_ConnectionPool;
	NMal250::TCDLinkList<CRealPoolEntry, CRealPoolEntry::CFreeLinkTranslator> mp_FreeConnectionPoolEntries;
	NMal250::TCLinkedList<NMal250::CPromise> mp_ConnectionPoolWaiters;
};

// With the free list declared to hold entries of the pool
// (DMibActorEntriesOf), as fp_CheckoutConnection will be annotated: what it
// gives is an entry of the pool, kept by the pool's Destroy guard, and taking
// from it isn't a removal from the pool.
struct CRealBackendEntriesOf : CPhaseActor
{
	TCFuture<int> fp_CheckoutConnection()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		if (mp_ConnectionPoolSize == 0)
			co_return 0;

		CRealPoolEntry *pEntry = nullptr;

		for (;;)
		{
			pEntry = mp_FreeConnectionPoolEntries.f_Pop();
			if (!pEntry)
			{
				if (mp_ConnectionPool.f_GetLen() >= mp_ConnectionPoolSize)
				{
					co_await mp_ConnectionPoolWaiters.f_InsertLast().f_Future();

					continue;
				}

				pEntry = &mp_ConnectionPool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'mp_ConnectionPool' is given away here, to 'f_InsertLast', w{{.*}}
			}

			if (!pEntry->m_bConnected)
			{
				auto ConnectResult = co_await pEntry->m_Client(&CClientActor::f_Connect, mp_Settings).f_Wrap();
				if (!ConnectResult)
				{
					pEntry->m_bConnected = false;
					pEntry->m_PreparedSelectCache.f_Clear();
					co_await fg_Connect();
					mp_FreeConnectionPoolEntries.f_InsertLast(pEntry);

					co_return 0;
				}

				pEntry->m_bConnected = true;
			}

			break;
		}

		co_return pEntry->m_bConnected ? 1 : 0;
	}

	// The release path: the entry given to a member function, captured by a
	// lambda that puts it back; the parameter is declared to point to an
	// entry, which the capture carries: into the pool, which loses it in
	// Destroy, so a use after a suspension needs a guard (must warn here;
	// clean with one, below).
	auto fp_MakeReleaseGuarded(DMibActorEntriesOf(mp_ConnectionPool) CRealPoolEntry *_pEntry)
	{
		return [this, pEntry = _pEntry]() -> TCFuture<int>
			{
				auto CheckDestroy = co_await f_CheckDestroyedOnResume();
				co_await fg_Connect();
				mp_FreeConnectionPoolEntries.f_InsertLast(pEntry);
				co_return 1;
			}
		;
	}

	auto fp_MakeRelease(DMibActorEntriesOf(mp_ConnectionPool) CRealPoolEntry *_pEntry)
	{
		return [this, pEntry = _pEntry]() -> TCFuture<int>
			{
				if (pEntry->m_bConnected)
				{
					mp_FreeConnectionPoolEntries.f_InsertFirst(pEntry);
					co_return 0;
				}
				co_await fg_Connect();
				mp_FreeConnectionPoolEntries.f_InsertLast(pEntry);
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
				co_return 1;
			}
		;
	}

	void fp_Checkout(bool _bNew)
	{
		CRealPoolEntry *pEntry = mp_FreeConnectionPoolEntries.f_Pop();
		if (_bNew)
			pEntry = &mp_ConnectionPool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_ConnectionPool' is given away here, to 'f_InsertLast', w{{.*}}
		(void)fp_MakeRelease(pEntry);
	}

	int mp_Settings = 0;
	unsigned mp_ConnectionPoolSize = 4;
	DMibActorEntries(Destroy) NMal250::TCLinkedList<CRealPoolEntry> mp_ConnectionPool;
	DMibActorEntriesOf(mp_ConnectionPool) NMal250::TCDLinkList<CRealPoolEntry, CRealPoolEntry::CFreeLinkTranslator> mp_FreeConnectionPoolEntries;
	NMal250::TCLinkedList<NMal250::CPromise> mp_ConnectionPoolWaiters;
};

// Must still warn, or report what is put in: no guard of the pool's phases,
// the pool not annotated, a value from another collection, what isn't an
// entry put in, a lookup given what it could give back, a pointer member
// stepped, the list given away, and a name that isn't a member.
namespace NMal250
{
	template <typename t_CValue>
	struct DMibIntrusiveCollection TCPopList
	{
		t_CValue *f_Pop();
		t_CValue *f_PopOr(t_CValue *_pDefault);
		void f_InsertLast(t_CValue *_pValue);
	};
}

void fg_TakeAll(NMal250::TCPopList<CPoolEntry> &_List);

struct CEntriesOfNeighbours : CPhaseActor
{
	TCFuture<int> f_Unguarded()
	{
		CPoolEntry *pEntry = mp_Free.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FromOther()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Free.f_Pop();
		if (!pEntry)
			pEntry = &mp_Other.f_InsertLast();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_GivenBack()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Free.f_PopOr(&mp_Other.f_InsertLast());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: the pointer member, guarded.
	TCFuture<int> f_Current()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = m_pCurrent;
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	void f_Insert(CPoolEntry *_pUnknown)
	{
		CPoolEntry Local;
		mp_Free.f_InsertLast(&Local);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_InsertLast(_pUnknown);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_InsertLast(&mp_Other.f_InsertLast());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		// Clean: entries of the pool, null, and what the pointer member holds.
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		mp_Free.f_InsertLast(nullptr);
		mp_Free.f_InsertLast(m_pCurrent);
	}

	void f_Assign()
	{
		CPoolEntry Local;
		m_pCurrent = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		m_pCurrent = nullptr;
		m_pCurrent = &Local;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		++m_pCurrent;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}

	void f_GiveAway()
	{
		fg_TakeAll(mp_Free);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	}

	// A parameter declared to point to an entry given what isn't one; a
	// capture of a parameter that isn't declared so put in the list.
	void fp_Release(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry);

	void f_GiveParameter()
	{
		CPoolEntry Local;
		fp_Release(&Local);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		fp_Release(&mp_Pool.f_InsertLast());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
	}

	auto f_CaptureUndeclared(CPoolEntry *_pEntry)
	{
		return [this, pEntry = _pEntry]
			{
				mp_Free.f_InsertLast(pEntry);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
			}
		;
	}

	// Clean: taking from it in any phase, which removes nothing from the pool.
	void f_Take()
	{
		(void)mp_Free.f_Pop();
	}

	DMibActorEntries(Destroy) NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	NMal250::TCLinkedList<CPoolEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) NMal250::TCPopList<CPoolEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Missing) NMal250::TCPopList<CPoolEntry> mp_Unnamed;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: 'mp_Unnamed' is declared to hold entries of 'mp_Missing' (DM{{.*}}
};

struct CEntriesOfPlainPool : CPhaseActor
{
	TCFuture<int> f_Checkout()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Free.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NMal250::TCPopList<CPoolEntry> mp_Free;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
};

// Round 319: what an annotated parameter, a reference to a local pointer and
// a capture hold where they are put in, as the classifier of their uses and
// the flow tell, not where they are made.
struct CEntriesOfRebound : CPhaseActor
{
	void fp_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		_pEntry = &mp_Other.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		mp_Free.f_InsertLast(_pEntry);
	}

	void f_ReferenceRebound()
	{
		CPoolEntry *pLocal = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		CPoolEntry *&rpLocal = pLocal;
		pLocal = &mp_Other.f_InsertLast();
		mp_Free.f_InsertLast(rpLocal);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
	}

	// Clean: what the local holds where it is put in is an entry.
	void f_ReferenceKept()
	{
		CPoolEntry *pLocal = &mp_Other.f_InsertLast();
		CPoolEntry *&rpLocal = pLocal;
		pLocal = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		mp_Free.f_InsertLast(rpLocal);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
	}

	void f_CaptureRebound()
	{
		[this, pEntry = &mp_Pool.f_InsertLast()]() mutable
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:20: warning: 'mp_Pool' is given away here, to 'f_InsertLast', where the c{{.*}}
		{
			pEntry = &mp_Other.f_InsertLast();
			mp_Free.f_InsertLast(pEntry);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		}();
	}

	DMibActorEntries(Destroy) NMal250::TCLinkedList<CPoolEntry> mp_Pool;
	NMal250::TCLinkedList<CPoolEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) NMal250::TCPopList<CPoolEntry> mp_Free;
};
