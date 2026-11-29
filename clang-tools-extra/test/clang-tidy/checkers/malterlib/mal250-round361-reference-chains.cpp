// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference,malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, the bounds of every recursive walk: what a local reference
// designates is told once per reference (stabilityIn, CProof's load and
// designates), so a chain of references each bound to a conditional over
// the one before is told in time linear in its length, and its answer isn't
// a depth limit's cut-off (lines marked // W must warn, // C must stay
// clean). 6 s in 69332a8f6a53 for the collection chain alone.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CEntry { int m_Value = 0; };
inline int g_X;
DMibStaticStorage inline int const *g_pS = &g_X;
struct CA : CPhaseActor
{
	TCFuture<int> f_CollectionChain(bool b)
	{
		auto &c0 = mp_Map;
		auto &c1 = b ? c0 : c0;
		auto &c2 = b ? c1 : c1;
		auto &c3 = b ? c2 : c2;
		auto &c4 = b ? c3 : c3;
		auto &c5 = b ? c4 : c4;
		auto &c6 = b ? c5 : c5;
		auto &c7 = b ? c6 : c6;
		auto &c8 = b ? c7 : c7;
		auto &c9 = b ? c8 : c8;
		auto &c10 = b ? c9 : c9;
		auto &c11 = b ? c10 : c10;
		auto &c12 = b ? c11 : c11;
		auto &c13 = b ? c12 : c12;
		auto &c14 = b ? c13 : c13;
		auto &c15 = b ? c14 : c14;
		auto &c16 = b ? c15 : c15;
		auto &c17 = b ? c16 : c16;
		auto &c18 = b ? c17 : c17;
		auto &c19 = b ? c18 : c18;
		auto &c20 = b ? c19 : c19;
		auto &c21 = b ? c20 : c20;
		auto &c22 = b ? c21 : c21;
		auto &c23 = b ? c22 : c22;
		auto &c24 = b ? c23 : c23;
		CEntry *e = c24.f_FindEqual(1);
		co_await fg_Wait();
		co_return e->m_Value; // W: an entry of a collection that isn't kept, as without the chain
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'e' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	void f_Designates(bool b)
	{
		int const &d0 = g_X;
		int const &d1 = b ? d0 : d0;
		int const &d2 = b ? d1 : d1;
		int const &d3 = b ? d2 : d2;
		int const &d4 = b ? d3 : d3;
		int const &d5 = b ? d4 : d4;
		int const &d6 = b ? d5 : d5;
		int const &d7 = b ? d6 : d6;
		int const &d8 = b ? d7 : d7;
		int const &d9 = b ? d8 : d8;
		int const &d10 = b ? d9 : d9;
		int const &d11 = b ? d10 : d10;
		int const &d12 = b ? d11 : d11;
		int const &d13 = b ? d12 : d12;
		int const &d14 = b ? d13 : d13;
		int const &d15 = b ? d14 : d14;
		int const &d16 = b ? d15 : d15;
		int const &d17 = b ? d16 : d16;
		int const &d18 = b ? d17 : d17;
		int const &d19 = b ? d18 : d18;
		int const &d20 = b ? d19 : d19;
		int const &d21 = b ? d20 : d20;
		int const &d22 = b ? d21 : d21;
		int const &d23 = b ? d22 : d22;
		int const &d24 = b ? d23 : d23;
		g_pS = &d24; // C (reported by 69332a8f6a53, cut off by the depth): static data
	}
	void f_Entry(bool b)
	{
		CEntry &e0 = *mp_Pool.f_FindEqual(1);
		CEntry &e1 = b ? e0 : e0;
		CEntry &e2 = b ? e1 : e1;
		CEntry &e3 = b ? e2 : e2;
		CEntry &e4 = b ? e3 : e3;
		CEntry &e5 = b ? e4 : e4;
		CEntry &e6 = b ? e5 : e5;
		CEntry &e7 = b ? e6 : e6;
		CEntry &e8 = b ? e7 : e7;
		CEntry &e9 = b ? e8 : e8;
		CEntry &e10 = b ? e9 : e9;
		CEntry &e11 = b ? e10 : e10;
		CEntry &e12 = b ? e11 : e11;
		CEntry &e13 = b ? e12 : e12;
		CEntry &e14 = b ? e13 : e13;
		CEntry &e15 = b ? e14 : e14;
		CEntry &e16 = b ? e15 : e15;
		CEntry &e17 = b ? e16 : e16;
		CEntry &e18 = b ? e17 : e17;
		CEntry &e19 = b ? e18 : e18;
		CEntry &e20 = b ? e19 : e19;
		CEntry &e21 = b ? e20 : e20;
		CEntry &e22 = b ? e21 : e21;
		CEntry &e23 = b ? e22 : e22;
		CEntry &e24 = b ? e23 : e23;
		mp_pCur = &e24; // C (reported by 69332a8f6a53, cut off by the depth): an entry of mp_Pool
	}
	NMib::NContainer::TCMap<int, CEntry> mp_Map;
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
};
