// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// D1: what a closure's root can prove of its captures. A constant capture (the `this` capture, a by-copy pointer that the
// closure never writes) designates by its form in the fresh-key index, so a closure's writes are indexed as a member
// function's (D1c); whether a closure writes a local it captures by reference is a scan of the closure's roots, so a local
// owner a closure only accesses stays the maker's (D1b); what the maker gives a capture (a by-copy pointer's value, what a
// captured reference designates, what a local captured by reference holds anywhere in the maker) is joined to what the
// closure's root assumes of it, never replacing it (D1a). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
template <typename t_CFunction>
struct TCKept
{
	template <typename t_CLambda>
	TCKept &operator = (t_CLambda &&_fLambda);
};

// NC: a constant capture designates by its form: the fresh-key identity inside a closure (D1c).
namespace NC
{
	using CKeyed = TCMap<NMib::NStr::CStr, int>;
	struct CNode { DMibActorEntries(Destroy, Owner) CKeyed m_Owned; };
	struct CApp : CPhaseActor
	{
		TCMap<int, CNode> mp_Nodes;
		TCKept<void ()> mp_fKept;
		void f_C1()
		{
			mp_fKept = [this] { auto Key = NMib::NCryptography::fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[1].m_Owned.f_Remove(Key); }; // C
		}
		void f_C2()
		{
			mp_fKept = [this] { auto Key = NMib::NCryptography::fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes[2].m_Owned.f_Remove(Key); }; // W (another element)
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
		}
		void f_C3()
		{
			mp_fKept = [this] { auto Key = NMib::NCryptography::fg_RandomID(mp_Nodes[1].m_Owned); mp_Nodes[1].m_Owned[Key]; mp_Nodes.f_Clear(); mp_Nodes[1].m_Owned.f_Remove(Key); }; // W (the collection changed between; its clearing too)
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:136: warning: 'm_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
		}
		void f_C4()
		{
			CApp *pSelf = this;
			mp_fKept = [pSelf]() mutable { auto Key = NMib::NCryptography::fg_RandomID(pSelf->mp_Nodes[1].m_Owned); pSelf->mp_Nodes[1].m_Owned[Key]; pSelf = nullptr; pSelf->mp_Nodes[1].m_Owned.f_Remove(Key); }; // W (a written capture: no form)
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'm_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
		}
		void f_C5()
		{
			CApp *pSelf = this;
			mp_fKept = [pSelf] { auto Key = NMib::NCryptography::fg_RandomID(pSelf->mp_Nodes[1].m_Owned); pSelf->mp_Nodes[1].m_Owned[Key]; pSelf->mp_Nodes[1].m_Owned.f_Remove(Key); }; // C (a by-copy pointer never written)
		}
	};
}

// NB: a local owner captured by reference by a closure that only accesses it stays closed (D1b): what it refers to is
// what it is assigned, the actor's member's.
namespace NB
{
	struct CState { DMibActorEntries(Destroy) TCMap<int, int> m_Items; };
	struct CApp : CPhaseActor
	{
		NMib::NStorage::TCSharedPointer<CState> mp_pState;
		DMibActorPhase(Destroy) void f_B1()
		{
			NMib::NStorage::TCSharedPointer<CState> pLocal;
			pLocal = mp_pState;
			(void)[&]() -> TCFuture<TCMap<int, int> *> { co_return &pLocal->m_Items; }(); // C (only accessed: what it refers to is the member's)
		}
		DMibActorPhase(Destroy) void f_B2()
		{
			NMib::NStorage::TCSharedPointer<CState> pLocal;
			pLocal = mp_pState;
			(void)[&]() -> TCFuture<TCMap<int, int> *> { pLocal = {}; co_return &pLocal->m_Items; }(); // W (the closure writes it)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_B3()
		{
			NMib::NStorage::TCSharedPointer<CState> pLocal;
			pLocal = mp_pState;
			(void)[&]() -> TCFuture<TCMap<int, int> *> { co_return &pLocal->m_Items; }(); // W (outside the phase: a change)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
	};
}

// NA: what the maker knows at a capture is the closure root's (D1a): what a by-reference capture of a reference
// designates, what the maker stores into a local it captures by reference (anywhere: the closure may run later), a
// by-copy pointer's value; joined to the closure's own defaults.
namespace NA
{
	using CMap = TCMap<int, int>;
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CMap mp_Other;
		CMap const &fp_Get() const { return mp_Items; }
		CMap const *fp_GetPtr() const { return &mp_Items; }
		void fp_GetOut(CMap const *&_pOut) const { _pOut = &mp_Items; }
		CMap const &fp_GetOther() const { return mp_Other; }
		void f_A1()
		{
			auto const &rG = fp_Get();
			(void)[&]() -> TCFuture<CMap *> { co_return &const_cast<CMap &>(rG); }(); // W (what the reference designates)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_A2()
		{
			auto pG = fp_GetPtr();
			(void)[&]() -> TCFuture<CMap *> { co_return const_cast<CMap *>(pG); }(); // W (what the maker stores into it)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_A3()
		{
			CMap const *pO = nullptr;
			fp_GetOut(pO);
			(void)[&]() -> TCFuture<CMap *> { co_return const_cast<CMap *>(pO); }(); // W (an out-parameter's store)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_A4()
		{
			CMap const *pG = &mp_Other;
			auto fLater = [&]() -> TCFuture<CMap *> { co_return const_cast<CMap *>(pG); }; // W (flow-insensitive: what it holds anywhere)
			pG = fp_GetPtr(); // (after the capture: the closure runs later)
			(void)fLater();
// CHECK-MESSAGES: :[[@LINE-3]]:46: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_A5()
		{
			auto pG = fp_GetPtr();
			(void)[pG]() -> TCFuture<CMap *> { co_return const_cast<CMap *>(pG); }(); // W (a by-copy member)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		}
		void f_A6()
		{
			auto const &rG = fp_GetOther();
			(void)[&]() -> TCFuture<CMap *> { co_return &const_cast<CMap &>(rG); }(); // C (another member)
		}
		void f_A7()
		{
			auto const &rG = fp_Get();
			(void)[&]() -> TCFuture<CMap const *> { co_return &rG; }(); // C (a const view leaves)
		}
		DMibActorPhase(Destroy) void f_A8()
		{
			auto const &rG = fp_Get();
			(void)[&]() -> TCFuture<CMap *> { co_return &const_cast<CMap &>(rG); }(); // C (in its phase: the maker's own object)
		}
	};
}
