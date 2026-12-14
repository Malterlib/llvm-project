// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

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
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is captured here by the lambda at line 47, which {{.*}}
		}
		void f_C2()
		{
			CMap *pItems = &mp_Other;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // C
			pItems = &mp_Items; // W (the closure may still see it)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Items' is put here in 'pItems', which a lambda captures {{.*}}
		}
		void f_C3()
		{
			CMap *pItems = &mp_Other;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // C (only another member)
		}
		void f_C4()
		{
			decltype(&mp_Items) aItems[] = {&mp_Items};
			(void)[&]() -> TCFuture<CMap *> { co_return aItems[0]; }(); // W (an element of a local array)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is captured here by the lambda at line 65, which {{.*}}
		}
		void f_C5()
		{
			auto pLocal = mp_pState;
			(void)[&]() -> TCFuture<CMap *> { co_return &pLocal->m_Items; }(); // W (a copy of a shared owner: the actor's state)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_Items' is captured here by the lambda at line 71, which c{{.*}}
		}
		void f_C6()
		{
			NMib::NStorage::TCSharedPointer<CState> pLocal(new CState);
			(void)[&]() -> TCFuture<CMap *> { co_return &pLocal->m_Items; }(); // C (made from a new object: its own)
		}
		void f_C7()
		{
			auto pLocal = mp_pState;
			(void)pLocal->m_Items; // C (only read)
		} // C (the end of the local copy is its own end)
		DMibActorPhase(Destroy) void f_C8()
		{
			auto *pItems = &mp_Items;
			(void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); // C (in its phase)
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
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Pool' is given away here where the check can't follow it,{{.*}}
				}
			;
		}
		DMibActorPhase(Destroy) void f_R2()
		{
			mp_fKept = [this]
				{
					mp_pHolder->m_Pool.mp_pImpl->m_Count = 0; // W (given away, also in its phase)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Pool' is given away here where the check can't follow it,{{.*}}
				}
			;
		}
		void f_R3() { mp_pHolder->m_Pool.mp_pImpl->m_Count = 0; } // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_Pool' is given away here where the check can't follow it,{{.*}}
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
		void f_Z3() { int Count = (&mp_Pool + 0)->mp_Count; (void)Count; } // C
		DMibActorPhase(Destroy) void f_Z4() { (&mp_Pool + 0)->mp_Count = 0; } // C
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
		void f_K1() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[1].m_Owned.f_Remove(Key); } // C
		void f_K2() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[2].m_Owned.f_Remove(Key); } // W (another element)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy, but i{{.*}}
		void f_K3() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes.f_Clear(); mp_Nodes[1].m_Owned.f_Remove(Key); } // W (the clear; the collection changed between)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'm_Owned' is declared to lose entries only in Destroy, but i{{.*}}
		void f_K4() { auto Key = fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[3]; mp_Nodes[1].m_Owned.f_Remove(Key); } // W (an add between)
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Owned' is declared to lose entries only in Destroy, but i{{.*}}
	};
}
