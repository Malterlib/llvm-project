// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 72 (the phase rows): the four groups the phase family's sample left, each at its general fact.
// W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CE { int m_V = 0; };
struct CPoolStorage { int m_Count = 0; };
template <typename t_CValue>
struct TCPool
{
	int mp_Count = 0;
	CPoolStorage *mp_pImpl = nullptr;
	void f_Clear();
	TCPool();
	~TCPool();
};
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CPoolHolder { DMibActorEntries(Destroy) TCPool<CE> m_Pool; };
template <typename t_CType>
struct TCUniquePointer
{
	t_CType *operator -> () const;
	t_CType &operator * () const;
};
template <typename t_CFunction>
struct TCKept
{
	template <typename t_CLambda>
	TCKept &operator = (t_CLambda &&_fLambda);
};

// NC: a local captured by reference into a closure that leaves: the closure leaves with what the stores reaching the
// capture put into the local (a hand-out where the closure is made); a store into it that a capture reaches is a
// hand-out where it is made (the closure may see it).
namespace NC
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CMap mp_Other;
		NMib::NStorage::TCSharedPointer<CState> mp_pState;
		void f_C1()
		{
			auto *pItems = &mp_Items;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // W (at the closure)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
		void f_C2()
		{
			CMap *pItems = &mp_Other;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // W [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			pItems = &mp_Items; // C (the closure may still see it) [switch R2: reported where the rule puts it]
		}
		void f_C3()
		{
			CMap *pItems = &mp_Other;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // C (only another member)
		}
		void f_C4()
		{
			decltype(&mp_Items) aItems[] = {&mp_Items}; // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is bound here to 'aItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			(void)[&]() -> TCFuture<CMap *> { co_return aItems[0]; }(); // C (an element of a local array) [switch R2: reported where the rule puts it]
		}
		void f_C5()
		{
			auto pLocal = mp_pState;
			(void)[&]() -> TCFuture<CMap *> { co_return &pLocal->m_Items; }(); // W (a copy of a shared owner: the actor's state)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
		void f_C6()
		{
			NMib::NStorage::TCSharedPointer<CState> pLocal(new CState);
			(void)[&]() -> TCFuture<CMap *> { co_return &pLocal->m_Items; }(); // W (made from a new object: its own) [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
		void f_C7()
		{
			auto pLocal = mp_pState;
			(void)pLocal->m_Items; // C (only read)
		} // C (the end of the local copy is its own end)
		DMibActorPhase(Destroy) void f_C8()
		{
			auto *pItems = &mp_Items;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // W (in its phase) [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
	};
}

// NR: the representation past the collection's own pointer, in a closure that leaves, where the closure's `this` makes
// the path longer than the solver names: the path limit's `Any` there is a dereference (a step by value into what the
// rows follow is never cut), so it is past the collection's own pointer: given away.
namespace NR
{
	struct CApp : CPhaseActor
	{
		TCUniquePointer<CPoolHolder> mp_pHolder;
		TCKept<void ()> mp_fKept;
		void f_R1()
		{
			mp_fKept = [this]
				{
					mp_pHolder->m_Pool.mp_pImpl->m_Count = 0; // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'm_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
				}
			;
		}
		DMibActorPhase(Destroy) void f_R2()
		{
			mp_fKept = [this]
				{
					mp_pHolder->m_Pool.mp_pImpl->m_Count = 0; // W (given away, also in its phase)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'm_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
				}
			;
		}
		void f_R3() { mp_pHolder->m_Pool.mp_pImpl->m_Count = 0; } // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	};
}

// NZ: a pointer stepped by a constant zero is the same place.
namespace NZ
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
		void f_Z1() { (&mp_Pool + 0)->mp_Count = 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
		void f_Z2() { auto *pPool = &mp_Pool + 0; pPool->mp_Count = 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
		void f_Z3() { int Count = (&mp_Pool + 0)->mp_Count; (void)Count; } // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		DMibActorPhase(Destroy) void f_Z4() { (&mp_Pool + 0)->mp_Count = 0; } // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	};
}

// NK: constants are values the rows compare: the element of one constant key of a listed collection is one element
// while the collection isn't changed between (an add, a removal, a call that may change it ends that).
namespace NK
{
	using CKeyed = TCMap<NMib::NStr::CStr, int>;
	struct CNode { DMibActorEntries(Destroy, Owner) CKeyed m_Owned; };
	struct CApp : CPhaseActor
	{
		TCMap<int, CNode> mp_Nodes;
		void f_K1() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[1].m_Owned.f_Remove(Key); } // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K2() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[2].m_Owned.f_Remove(Key); } // W (another element)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K3() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes.f_Clear(); mp_Nodes[1].m_Owned.f_Remove(Key); } // W (the clear; the collection changed between)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K4() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[3]; mp_Nodes[1].m_Owned.f_Remove(Key); } // W (an add between)
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	};
}
