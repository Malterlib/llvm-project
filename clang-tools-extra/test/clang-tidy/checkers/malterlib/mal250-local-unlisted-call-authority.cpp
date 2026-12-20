// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// FB2: a call the lists don't classify (a function given a callable, a virtual one) is a call that needs authority, as a
// function no list names does (2(a)), and authority is what the function's own storage has (3: a local copy, a temporary)
// and what a function of the phases and a constructor have over their own object. Where the collection is the own
// object's outside the phases, or another's, it is reported. W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace NUnlistedCall
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit);
		virtual void f_Visit();
	};
}
struct CH
{
	DMibActorEntries(Destroy) NUnlistedCall::TCMap<int, int> m_M;
};
struct CApp : NMib::NConcurrency::CActor
{
	CH mp_H;
	CApp() { mp_H.m_M.f_ForEach([](auto &) {}); } // C: a constructor on its own object
	void f_LocalCopy()
	{
		auto LocalCopy = mp_H;
		LocalCopy.m_M.f_ForEach([](auto &) {}); // C: the function's own storage
		LocalCopy.m_M.f_Visit(); // C
	}
	void f_Own() { mp_H.m_M.f_ForEach([](auto &) {}); } // W: the own object's, outside the phases
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_M' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	void f_OwnVirtual() { mp_H.m_M.f_Visit(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_M' is declared to lose entries only in Destroy, but 'f_Visit' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	void f_Other(CApp *_pOther) { _pOther->mp_H.m_M.f_ForEach([](auto &) {}); } // W: another object's
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_M' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		mp_H.m_M.f_ForEach([](auto &) {}); // C: authority
		mp_H.m_M.f_Visit(); // C
	}
	DMibActorPhase(Destroy) void fp_Other(CApp *_pOther) { _pOther->mp_H.m_M.f_ForEach([](auto &) {}); } // C: a phase function's parameter, judged at its callers
};
