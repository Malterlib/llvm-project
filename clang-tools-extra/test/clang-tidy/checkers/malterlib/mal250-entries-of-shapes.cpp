// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319, DMibActorEntriesOf restated: what may be annotated and which
// type carries the entries (S1), the entry credited, never the slot of the
// annotated collection (S2), the object of the function (S3), and the
// verification entry points (S5).

#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

namespace NShapes
{
	template <typename t_CValue>
	struct TCLinkedList
	{
		t_CValue &f_InsertLast() { return fg_ModelResult<t_CValue &>(*this); }
		t_CValue *f_GetFirst() { return fg_ModelResult<t_CValue *>(*this); }
	};

	// An index of pointers to entries.
	template <typename t_CValue>
	struct TCIndex
	{
		t_CValue &f_Get(int _iIndex) { return fg_ModelResult<t_CValue &>(*this); }
		t_CValue const &f_Get(int _iIndex) const;
		t_CValue f_PopLast();
		void f_Insert(t_CValue const &_Value);
	};

	// A map: its keys and its policies are never what it holds.
	template <typename t_CKey, typename t_CValue, typename t_CCompare = int>
	struct TCMap
	{
		void f_Insert(t_CKey const &_Key, t_CValue const &_Value);
	};

	template <typename t_CValue>
	struct TCVectorLike
	{
		t_CValue *begin();
		t_CValue *end();
	};

	template <typename t_CValue>
	struct DMibIntrusiveCollection TCFreeList
	{
		t_CValue *f_Pop();
		void f_InsertLast(t_CValue *_pValue) {}
	};
}

struct CPoolEntry
{ CIntrusiveTestLink m_TestLink; // the intrusive form needs a link (round 327)
	int m_Client = 0;
};

struct COtherEntry
{
	int m_Value = 0;
};

TCFuture<int> fg_Connect();
CPoolEntry g_Entry;
CPoolEntry *g_pEntry = &g_Entry;

struct CPoolBase
{
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
};

struct COtherBase
{
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
};

struct CShapes : CPhaseActor
{
	// Must warn: a collection that owns copies of the entries; one of what
	// isn't an entry; a map whose keys, not values, point to entries.
	DMibActorEntriesOf(mp_Pool) TCVector<CPoolEntry> mp_Copies;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:51: warning: 'mp_Copies' is declared to hold entries of 'mp_Pool' (DMibAc{{.*}}
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<COtherEntry> mp_Unrelated;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:63: warning: 'mp_Unrelated' is declared to hold entries of 'mp_Pool' (DMi{{.*}}
	DMibActorEntriesOf(mp_Pool) NShapes::TCMap<CPoolEntry *, int> mp_ByEntry;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: 'mp_ByEntry' is declared to hold entries of 'mp_Pool' (DMibA{{.*}}

	// Must warn: a function with no implicit object to name a member of.
	static void fs_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: '_pEntry' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}

	// Must warn: a default argument and a default member initializer that
	// aren't entries.
	void fp_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry = g_pEntry);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void f_PutDefault()
	{
		fp_Put();
	}
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pDefault = &g_Entry;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:55: warning: 'm_pDefault' is declared to point to an entry of 'mp_Pool' ({{.*}}

	// Clean: a value-initialized pointer is null and a collection made empty
	// holds none; the values of a map of pointers to entries, by value, and
	// not its keys.
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pNull{};
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free{};
	void f_Map(CPoolEntry *_pUnknown)
	{
		mp_Values.f_Insert(1, &mp_Pool.f_InsertLast());
		(void)_pUnknown;
	}

	// Must warn: a reference to the slot of the index outlives what keeps the
	// pool's entries, as the index can lose it; clean: the pointer loaded from
	// it, or given by value, is an entry kept under the guard.
	TCFuture<int> f_Slot()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *const &rpSlot = mp_Index.f_Get(0); // C in the phase check (reported by e07b8e655b6f): a slot is a slot, bound to a reference to const as an annotated pointer named directly (round 332)
		co_await fg_Connect();
		co_return rpSlot->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'rpSlot' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_Loaded()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Index.f_Get(0);
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	TCFuture<int> f_ByValue()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Index.f_PopLast();
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	// Clean: the index is given an entry, also into a slot it gives; must
	// warn given what isn't one, or a slot given away that isn't const.
	void f_Index(CPoolEntry *_pUnknown)
	{
		mp_Index.f_Insert(&mp_Pool.f_InsertLast());
		mp_Index.f_Get(0) = &mp_Pool.f_InsertLast();
		mp_Index.f_Insert(_pUnknown);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:21: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.f_Get(1) = _pUnknown;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		CPoolEntry *&rpSlot = mp_Index.f_Get(2);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		rpSlot = _pUnknown;
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCIndex<CPoolEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) NShapes::TCMap<int, CPoolEntry *> mp_Values;
};

// Must warn: a member that isn't declared to own its entries credits nothing;
// one that two bases have is no one member.
struct CUnowned : CPhaseActor
{
	NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:62: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
};

struct CAmbiguous : CPhaseActor, CPoolBase, COtherBase
{
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:62: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
};

// Must warn: of a member kept by the Owner rule, an entry from a collection
// of its entries isn't kept, as only a lookup into the member shows its key
// (S6).
struct COwnerRule : CPhaseActor
{
	TCFuture<int> f_FromFree()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Free.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	DMibActorEntries(Destroy, Owner) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free;
};

// Must warn: an override declared otherwise than what it overrides; a pointer
// to a member function with an annotated parameter; a pointer to the
// annotated member that isn't to const. Clean: an override declared the same.
struct CVirtualBase : CPhaseActor
{
	virtual void f_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry);
	virtual void f_Other(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry);

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free;
};

struct CVirtualDerived : CVirtualBase
{
	void f_Put(CPoolEntry *_pEntry) override;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: '_pEntry' of 'f_Put' isn't declared to hold entries (DMibAct{{.*}}
	void f_Other(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry) override;

	void f_Pointers()
	{
		auto pPut = &CVirtualBase::f_Put;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: a pointer to 'f_Put', which has a parameter declared to hold{{.*}}
		auto pFree = &CVirtualDerived::mp_Free;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: a pointer to 'mp_Free', a member declared to hold entries of{{.*}}
		(void)pPut;
		(void)pFree;
	}
};

// Round 319 audit: slots of an index written through what its iterators and
// loops give; an index initialized by a constructor; an argument for another
// object, also one a constructor makes; an annotation only on a later
// declaration; a parameter reassigned in a member initializer.
CPoolEntry *g_pForeign = nullptr;
struct CAuditEntries : CPhaseActor
{
	CAuditEntries(NShapes::TCVectorLike<CPoolEntry *> const &_Refs)
		: mp_Index(_Refs)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:5: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	{
	}

	CAuditEntries(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry, int _Value)
		: mp_Other((_pEntry = g_pForeign, _Value))
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		, m_pCurrent(_pEntry)
	{
	}

	void f_Slots(CPoolEntry *_pUnknown)
	{
		for (CPoolEntry *&rpSlot : mp_Index)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:30: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
			rpSlot = _pUnknown;
		*mp_Index.begin() = _pUnknown;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:4: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		// Clean: an entry put in.
		*mp_Index.begin() = &mp_Pool.f_InsertLast();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:4: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}

	void f_Give(CAuditEntries &_Other)
	{
		_Other.fp_Put(&mp_Pool.f_InsertLast());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		// Clean: null, and an entry of this given to this.
		_Other.fp_Put(nullptr);
		fp_Put(&mp_Pool.f_InsertLast());
	}

	void fp_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		m_pCurrent = _pEntry;
	}

	void fp_Later(CPoolEntry *_pEntry);

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCVectorLike<CPoolEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
	int mp_Other = 0;
};

void CAuditEntries::fp_Later(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:70: warning: '_pEntry' is declared to hold entries (DMibActorEntriesOf) h{{.*}}
{
	m_pCurrent = _pEntry; // W stated only later, it credits nothing (round 324)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' {{.*}}
}

// S3 in the coroutine check: what an annotated member or collection of
// another object of the class holds isn't an entry of this object's member,
// which this object's guards keep; of this object's own, it is.
struct CSameObject : CPhaseActor
{
	TCFuture<int> f_OtherCurrent(CSameObject *_pOther)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = _pOther->m_pCurrent;
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_OtherFree(CSameObject &_Other)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = _Other.mp_Free.f_Pop();
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: an annotated pointer member read, or an annotated parameter
	// captured, used after a suspension that no guard keeps.
	TCFuture<int> f_OwnCurrentUnguarded()
	{
		CPoolEntry *pEntry = m_pCurrent;
		co_await fg_Connect();
		co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	auto fp_MakeRelease(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		return [this, pEntry = _pEntry]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return pEntry->m_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			}
		;
	}

	TCFuture<int> f_OwnCurrent()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = m_pCurrent;
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
};

// Round 319 piece-2 shapes: an element type declared by a base; a temporary
// copy of an entry; an object made by aggregate initialization; a collection
// replaced as a whole; a const member function of a collection with mutable
// storage; a const overload of a function given the collection; a member
// function given no entry that can put one in; a pointer member assigned
// twice in one expression.
namespace NRest
{
	struct CIndexBase
	{
		using value_type = CPoolEntry *;
	};
	struct CInheritedIndex : CIndexBase
	{
		CPoolEntry *&f_Get(int _iIndex) { return fg_ModelResult<CPoolEntry *&>(*this); }
		CPoolEntry *const &f_Get(int _iIndex) const;
	};

	template <typename t_CValue>
	struct DMibIntrusiveCollection TCStash
	{
		void f_Stash(t_CValue *_pValue) const;
		bool f_IsEmpty() const;
		mutable t_CValue *m_pStashed = nullptr;
	};

	template <typename t_CValue>
	struct DMibIntrusiveCollection TCPlainList
	{
		t_CValue *f_Pop();
		void f_Insert(t_CValue *_pValue);
		void f_Emplace(int _Value);
		void f_Clear();
		TCPlainList &operator = (int _Value);
	};

	struct CHolder
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:9: warning: 'CHolder' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf){{.*}}
	{
		DMibActorEntries(Destroy) TCLinkedList<CPoolEntry> mp_Pool;
		DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pEntry = nullptr;
	};
}

void fg_Handoff(NShapes::TCLinkedList<CPoolEntry> &_List);
void fg_Handoff(NShapes::TCLinkedList<CPoolEntry> const &_List);
void fg_HandoffFree(NRest::TCPlainList<CPoolEntry> &_List);
void fg_HandoffFree(NRest::TCPlainList<CPoolEntry> const &_List);

struct CRest : CPhaseActor
{
	void fp_Set(DMibActorEntriesOf(mp_Pool) CPoolEntry const &_Entry);

	void f_Shapes(CPoolEntry *_pUnknown)
	{
		// Must warn: a copy made of an entry isn't one.
		fp_Set(CPoolEntry(*mp_Pool.f_GetFirst()));
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_Entry' is declared to point to an entry of 'mp_Pool' (DMib{{.*}}
		// Clean: the entry itself.
		fp_Set(*mp_Pool.f_GetFirst());
		// Must warn: an object made here, whose pool is its own; clean: null.
		NRest::CHolder Made{{}, &mp_Pool.f_InsertLast()};
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:27: warning: 'm_pEntry' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
		NRest::CHolder Null{{}, nullptr};
		(void)Made;
		(void)Null;
		// Must warn: replaced as a whole, whatever it is given.
		mp_Plain = mp_Other;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Plain' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Plain = 1;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Plain' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		// Must warn: a const member function that stores in mutable storage;
		// clean: one that only reads.
		mp_Stash.f_Stash(_pUnknown);
		(void)mp_Stash.f_IsEmpty();
		// Must warn: given where a const overload exists but isn't chosen.
		fg_HandoffFree(mp_Plain);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:18: warning: 'mp_Plain' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		// Must warn: given no entry, it can put one in; clean: taking, and a
		// removal.
		mp_Plain.f_Emplace(1);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Plain' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		(void)mp_Plain.f_Pop();
		mp_Plain.f_Clear();
		// Must warn: assigned an entry, then what isn't one.
		(m_pCurrent = &mp_Pool.f_InsertLast()) = _pUnknown;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:44: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NRest::CInheritedIndex mp_Inherited;
	DMibActorEntriesOf(mp_Pool) NRest::TCStash<CPoolEntry> mp_Stash;
	DMibActorEntriesOf(mp_Pool) NRest::TCPlainList<CPoolEntry> mp_Plain;
	NRest::TCPlainList<CPoolEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
};

// Round 320 declaration and credit: a declared owner of any kind holds its
// own elements (must warn); an override in a class with its own member of the
// name names another one (must warn); a conditional of two collections is
// credited only when they are alike, of one type and the same phases (clean
// here; of different types or phases it isn't credited).
namespace NRound320
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
	};
}
struct COwnerKinds : CPhaseActor
{
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NRound320::TCMap<int, CPoolEntry> mp_Cache;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: 'mp_Cache' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	DMibActorEntriesOf(mp_Pool) NShapes::TCLinkedList<CPoolEntry> mp_Copy;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: 'mp_Copy' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
};

struct COverrideBase : CPhaseActor
{
	virtual void f_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry);
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
};
struct COverrideOwn : COverrideBase
{
	void f_Put(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry) override;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: '_pEntry' of 'f_Put' isn't declared to hold entries (DMibAct{{.*}}
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
};

struct CTwoCollections : CPhaseActor
{
	TCFuture<int> f_Either(bool _bFirst)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = (_bFirst ? mp_List : mp_Map).f_GetFirst();
		co_await fg_Connect();
		co_return pEntry->m_Client;
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_List;
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Map;
};

// Round 320 credit, entries-of rows 39-48 (// W must warn, // C clean).
namespace NR320
{
	template <typename t_CValue>
	struct TCIndex
	{
		t_CValue &f_Get(int _iIndex) { return fg_ModelResult<t_CValue &>(*this); }
		t_CValue const &f_Get(int _iIndex) const;
		t_CValue const &f_Find(CPoolEntry const &_Entry);
	};
}
CPoolEntry *g_pForeign320 = nullptr;
void fg_Keep320(CPoolEntry **_ppEntry);

struct CEntries320 : CDistributedAppActor
{
	// 39: reassigned, an annotated parameter holds what it was given last.
	TCFuture<int> f_Reassigned(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		_pEntry = mp_Other.f_GetFirst();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		CPoolEntry *pEntry = _pEntry;
		co_await fg_Connect();
		co_return pEntry->m_Client; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// 40: used directly after a suspension no guard keeps; clean with one.
	TCFuture<int> f_Direct(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		co_await fg_Connect();
		co_return _pEntry->m_Client; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_pEntry' refers into the data of the actor and is used afte{{.*}}
	}

	TCFuture<int> f_DirectGuarded(DMibActorEntriesOf(mp_Pool) CPoolEntry *_pEntry)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		co_await fg_Connect();
		co_return _pEntry->m_Client; // C
	}

	// 41: captured by a detached closure, it needs a guard of Destroy even of
	// a pool that never loses entries.
	auto f_Detached(DMibActorEntriesOf(mp_Kept) CPoolEntry *_pEntry)
	{
		return [this, pEntry = _pEntry]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return pEntry->m_Client; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			}
		;
	}

	// 42: a loaded entry of an index that is also an owner is kept by the
	// pool's rules.
	TCFuture<int> f_DoubleIndex()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = mp_Double.f_Get(0);
		co_await fg_Connect();
		co_return pEntry->m_Client; // W (pool loses entries in StopApp too)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// 43: a slot loaded in parentheses.
	TCFuture<int> f_Parenthesized()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = (mp_Index.f_Get(0));
		co_await fg_Connect();
		co_return pEntry->m_Client; // C
	}

	// 45: an annotated reference member.
	TCFuture<int> f_ReferenceMember()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = &m_rCurrent;
		co_await fg_Connect();
		co_return pEntry->m_Client; // C
	}

	// 46: an unkept copy still goes stale when a phase it needs starts.
	TCFuture<int> f_CopyThenStop()
	{
		auto CheckStop = co_await fp_CheckStoppedOrDestroyedOnResume();
		CPoolEntry *p = &mp_Stopping.f_InsertLast();
		CPoolEntry *q = nullptr;
		fg_Keep320(&q);
		q = p;
		co_await f_StopApp();
		co_return q->m_Client; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}

	// 48: an arm that holds nothing of the data needs nothing.
	TCFuture<int> f_LocalArm(bool _bLocal)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry Local;
		CPoolEntry *pEntry = _bLocal ? &Local : mp_Pool.f_GetFirst();
		co_await fg_Connect();
		co_return pEntry->m_Client; // C
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntries(Destroy, StopApp) NShapes::TCLinkedList<CPoolEntry> mp_Stopping;
	DMibActorEntries() NShapes::TCLinkedList<CPoolEntry> mp_Kept;
	NShapes::TCLinkedList<CPoolEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) NR320::TCIndex<CPoolEntry *> mp_Index;
	DMibActorEntries(Destroy) DMibActorEntriesOf(mp_Stopping) NR320::TCIndex<CPoolEntry *> mp_Double;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:89: warning: 'mp_Double' is declared DMibActorEntries, but its type, 'NR320{{.*}}
	DMibActorEntriesOf(mp_Pool) CPoolEntry &m_rCurrent;
};

// Round 320 declaration rows 35, 36 (// W must warn, // C clean).
struct CPoolHolder320 : CPhaseActor
{
	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
};
struct CLeft320 : CPoolHolder320 {};
struct CRight320 : CPoolHolder320 {};
struct CDiamond320 : CLeft320, CRight320
{
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr; // W (ambiguous)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:42: warning: 'm_pCurrent' is declared to hold entries of 'mp_Pool' (DMibA{{.*}}
};
struct CUsing320 : CPoolHolder320
{
	using CPoolHolder320::mp_Pool;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr; // C
	void fp_ByValue(DMibActorEntriesOf(mp_Pool) NShapes::TCFreeList<CPoolEntry> _List); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:78: warning: '_List' is declared to hold entries of 'mp_Pool' (DMibActorE{{.*}}
	DMibActorEntriesOf(mp_Pool) CPoolEntry *fp_Result(); // C (a member function's result)
};
DMibActorEntriesOf(mp_Pool) CPoolEntry *g_pEntry320 = nullptr; // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:41: warning: 'g_pEntry320' is declared to hold entries (DMibActorEntriesO{{.*}}
DMibActorEntriesOf(mp_Pool) CPoolEntry *fg_Entry320(); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:41: warning: 'fg_Entry320' is declared to give an entry (DMibActorEntries{{.*}}

// RULES section 0: a member function declared to give an entry of a member
// of its object (DMibActorEntriesOf on its result) is credited at its calls
// and verified at each of its returns (// W must warn, // C clean).
struct CEntryResult : CPhaseActor
{
	DMibActorEntriesOf(mp_Pool) CPoolEntry *fp_Pick(int _iIndex)
	{
		if (_iIndex == 0)
			return nullptr; // C
		if (_iIndex == 1)
			return &mp_Pool.f_InsertLast(); // C
		return g_pForeign320; // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: 'fp_Pick' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	}

	TCFuture<int> f_Use()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CPoolEntry *pEntry = fp_Pick(1);
		co_await fg_Connect();
		co_return pEntry->m_Client; // C
	}

	void f_Put()
	{
		m_pCurrent = fp_Pick(1); // C
		m_pCurrent = g_pForeign320; // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}

	DMibActorEntries(Destroy) NShapes::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
};
