// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// D1: what a closure's root can prove of its captures. A constant capture (the `this` capture, a by-copy pointer that the
// closure never writes) designates by its form in the fresh-key index, so a closure's writes are indexed as a member
// function's (D1c). W: reported, C: not.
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
