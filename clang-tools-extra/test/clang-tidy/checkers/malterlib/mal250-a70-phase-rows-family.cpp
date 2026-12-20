// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 70 (the phase rows): the defects the phase family's new kinds found, each fixed at its general fact.
// W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_V = 0; };
struct CPoolStorage { int m_Count = 0; };
// (Not an aggregate: a class with constructors of its own, as the framework's containers.)
template <typename t_CValue>
struct TCPool
{
	int mp_Count = 0;
	CPoolStorage *mp_pImpl = nullptr;
	void f_Clear();
	int *f_Unlisted();
	TCPool();
	~TCPool();
};
void fg_SetInt(int *_pValue);

// NR: a pointer or reference member declared DMibActorEntries names its referent: the representation of what it names
// is the collection's, reached through its dereference (only a further dereference is past the collection's own
// pointer).
namespace NR
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
		DMibActorEntries(Destroy) TCPool<CE> *mp_pRef = &mp_Pool;
		int *mp_pKept = nullptr;
		void f_R1() { (*mp_pRef).mp_Count = 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_pRef' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void f_R2() { mp_pRef->mp_pImpl->m_Count = 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_pRef' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void f_R3() { fg_SetInt(&mp_pRef->mp_Count); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_pRef' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void f_R4() { int Count = mp_pRef->mp_Count; (void)Count; } // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_pRef' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		DMibActorPhase(Destroy) void f_R5() { mp_pRef->mp_Count = 0; } // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_pRef' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void f_R6() { *mp_pRef->f_Unlisted() = 0; } // W (a write through a view of its representation)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_pRef' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: 'mp_pRef' is declared to lose entries only in Destroy, but 'f_Unlisted' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it, list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_R7() { mp_pKept = mp_pRef->f_Unlisted(); } // W (kept)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_pRef' is declared to lose entries only in Destroy, but 'f_Unlisted' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it, list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	};
}

// NK: a fresh key's credit needs the node it was made for to be the one it is removed from: a pointer loaded at both
// is one object only when no write of it is on a way between them (also around a loop's back edge, and of a pointer
// a form names, `this->mp_pCur` in a closure); a member whose address the template's own code takes (a default member
// initializer no constructor instantiated) can be written through that address.
namespace NK
{
	using CKeyed = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;
	struct CNode
	{
		DMibActorEntries(Destroy, Owner) CKeyed m_Owned;
	};
	struct CApp : CPhaseActor
	{
		CNode *mp_pCur = nullptr;
		CNode *mp_pNext = nullptr;
		CNode **mp_ppCur = &mp_pCur;
		void f_K1()
		{
			for (int i = 0; i < 2; ++i)
			{
				auto Key = fg_RandomID(mp_pCur->m_Owned);
				mp_pCur->m_Owned[Key];
				*mp_ppCur = mp_pNext;
				mp_pCur->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
			}
		}
		void f_K2()
		{
			auto fRun = [this]
			{
				auto Key = fg_RandomID(mp_pCur->m_Owned);
				mp_pCur->m_Owned[Key];
				mp_pCur = mp_pNext;
				mp_pCur->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
			};
			fRun();
		}
		void f_K3()
		{
			for (int i = 0; i < 2; ++i)
			{
				auto Key = fg_RandomID(mp_pCur->m_Owned);
				mp_pCur->m_Owned[Key];
				mp_pCur->m_Owned.f_Remove(Key); // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
			}
		}
	};
	template <typename t_CDummy>
	struct TCApp : CPhaseActor
	{
		CNode *mp_pCur = nullptr;
		CNode *mp_pNext = nullptr;
		CNode **mp_ppCur = &mp_pCur;
		void f_K4()
		{
			auto Key = fg_RandomID(mp_pCur->m_Owned);
			mp_pCur->m_Owned[Key];
			*mp_ppCur = mp_pNext;
			mp_pCur->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
		}
	};
	template struct TCApp<int>;
}

// NB: a call written on a class no list names, a base of a listed container, given a callable: the listed
// collection's row where the object is one derived from it (given away), as through the collection itself.
namespace NB
{
	template <typename t_CValue>
	struct TCListBase
	{
		TCListBase();
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit);
	};
	template <typename t_CValue>
	struct TCPoolList : TCListBase<t_CValue>
	{
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPoolList<CE> mp_List;
		void f_B1()
		{
			auto &rBase = static_cast<TCListBase<CE> &>(mp_List);
			rBase.f_ForEach([](auto &) {}); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
		}
	};
}

// NH: a class no list names holds the holders its template is made with only if its layout can hold one; the own
// object's holder reached through a closure's `this` capture is named; a holder given to code that isn't known (a
// virtual call that isn't final, a function pointer) is a change where given.
namespace NH
{
	struct CHolder
	{
		DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items;
	};
	template <typename t_CType>
	struct TCTaker
	{
		virtual void f_Take(t_CType &_Value) = 0;
	};
	template <typename t_CType>
	struct TCBag
	{
		t_CType *mp_pData = nullptr;
		void f_Clear();
	};
	extern TCTaker<CHolder> *g_pTaker;
	struct CApp : CPhaseActor
	{
		CHolder mp_Holder;
		TCBag<CHolder> mp_Bag;
		DMibActorPhase(Destroy) void f_H1() { g_pTaker->f_Take(mp_Holder); } // C (code that isn't known keeps it: given away also in the phase, Assignment 75 X3) [switch R1: a holder handed on keeps its annotation]
		void f_H2() { g_pTaker->f_Take(mp_Holder); } // C [switch R1: a holder handed on keeps its annotation]
		void f_H3() { mp_Bag.f_Clear(); } // W [impl88 D18: declared by its name or declaration, judged at the call; C before] was: C [switch R1: a holder handed on keeps its annotation]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Clear' here without the authority of those phases on its own object (names rule N2)
		void f_H4()
		{
			auto fRun = [this] { g_pTaker->f_Take(mp_Holder); }; // C [switch R1: a holder handed on keeps its annotation]
			fRun();
		}
	};
}

// NV: made a pointer to its own class again (a cast back from `void *`), the address designates the collection: only
// read, a read; written through, a change where written.
namespace NV
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_Items;
		void const *fp_Raw() const { return &mp_Items; }
		void f_V1()
		{
			auto Copy = *static_cast<NMib::NContainer::TCMap<int, int> *>(const_cast<void *>(fp_Raw())); // W (the conversion; the copy itself reads) [impl85 R3 section 10 (a const view of bytes made a collection): reported where it is converted, whatever is done after; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
			(void)Copy;
		}
		void f_V2()
		{
			static_cast<NMib::NContainer::TCMap<int, int> *>(const_cast<void *>(fp_Raw()))->f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
		}
	};
}

// NL: a loop's variable is one node within one turn: the key made fresh for its collection is credited while the
// variable isn't written between the key's making, the add and the removal; a write between ends it.
namespace NL
{
	using CKeyed = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;
	struct CNode
	{
		DMibActorEntries(Destroy, Owner) CKeyed m_Owned;
		CNode *m_pNext = nullptr;
	};
	struct CApp : CPhaseActor
	{
		CNode *mp_pFirst = nullptr;
		void f_L1()
		{
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
			{
				auto Key = fg_RandomID(pNode->m_Owned);
				pNode->m_Owned[Key];
				pNode->m_Owned.f_Remove(Key); // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
			}
		}
		void f_L2()
		{
			for (CNode *pNode = mp_pFirst; pNode && pNode->m_pNext;)
			{
				auto Key = fg_RandomID(pNode->m_Owned);
				pNode->m_Owned[Key];
				pNode = pNode->m_pNext;
				pNode->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned) (names rule N5)
			}
		}
	};
}

// NG: a call written on a class no list names is judged as any other call (its generic callee too): a member function
// of a class template made with the holder's class, a final override with a body, is generic code given the holder,
// a change at the call; a generic lambda is never called in place, its body judged as a body of its own.
namespace NG
{
	struct CHolder
	{
		DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items;
	};
	template <typename t_CType>
	struct TCBaseTaker
	{
		virtual void f_Take(t_CType &_Value) = 0;
	};
	template <typename t_CType>
	struct TCFinalTaker final : TCBaseTaker<t_CType>
	{
		void f_Take(t_CType &_Value) final { _Value = t_CType{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	};
	struct CApp : CPhaseActor
	{
		CHolder mp_Holder;
		void f_G1() { TCFinalTaker<CHolder>().f_Take(mp_Holder); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_G2() { TCFinalTaker<CHolder>().f_Take(mp_Holder); } // C
		DMibActorPhase(Destroy) void f_G3()
		{
			auto fReset = [](auto &_Value) { _Value = {}; }; // C (in its body) [switch R3 D7]
			fReset(mp_Holder);
		}
	};
}

// NE: a pointer member whose address the root itself keeps (a default member initializer a constructor runs): what
// may write it through that address is modelled, the fresh key credited when nothing writes it between.
namespace NE
{
	using CKeyed = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;
	struct CNode
	{
		DMibActorEntries(Destroy, Owner) CKeyed m_Owned;
	};
	struct CKeep
	{
		CNode **m_ppNode = nullptr;
	};
	struct CApp : CPhaseActor
	{
		CNode *mp_pCur = nullptr;
		CKeep mp_Keep{&mp_pCur};
		CApp()
		{
			auto Key = fg_RandomID(mp_pCur->m_Owned);
			mp_pCur->m_Owned[Key];
			mp_pCur->m_Owned.f_Remove(Key); // C
		}
	};
}

// NC: a holder's address kept in a constructor is given away, as the collection's is; generic code given a container
// of holders is given its elements, reached through the container (in a constructor too).
namespace NC
{
	struct CHolder
	{
		DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items;
	};
	template <typename t_CType>
	void fg_ResetFirst(NMib::NContainer::TCVector<t_CType> &_Vector);
	struct CApp : CPhaseActor
	{
		CHolder mp_Holder;
		CHolder *mp_pKept = nullptr;
		NMib::NContainer::TCVector<CHolder> mp_Holders;
		CApp()
		{
			mp_pKept = &mp_Holder; // C [switch R1: a holder handed on keeps its annotation]
			fg_ResetFirst(mp_Holders); // C [switch R1: a holder handed on keeps its annotation]
		}
		void f_C1() { fg_ResetFirst(mp_Holders); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_C2() { fg_ResetFirst(mp_Holders); } // C
	};
}

// NX: a function of ConstructionFunctions (the framework's fg_ConstructActor, built in) is the construction of its
// class with the arguments past its skip: a constructor that isn't generic code is judged in its body, so the holder
// given to it is nothing at the call; a generic one is generic code given it.
namespace NMib::NConcurrency
{
	template <typename tf_CActor, typename ...tfp_CParams>
	tf_CActor *fg_ConstructActor(tfp_CParams &&...p_Params);
}
namespace NX
{
	struct CInternal
	{
		DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items;
		void f_Init();
	};
	struct CHandler
	{
		CHandler(CInternal *_pInternal);
	};
	template <typename t_CType>
	struct TCHandler
	{
		TCHandler(t_CType *_pValue) { *_pValue = t_CType{}; }
	};
	template <typename t_CType>
	void fg_Generic(t_CType *_pValue);
	void CInternal::f_Init()
	{
		NMib::NConcurrency::fg_ConstructActor<CHandler>(this); // C
		NMib::NConcurrency::fg_ConstructActor<TCHandler<CInternal>>(this); // C [switch R1: a holder handed on keeps its annotation]
		fg_Generic(this); // C [switch R1: a holder handed on keeps its annotation]
	}
}
