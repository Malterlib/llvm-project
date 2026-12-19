// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Two defects about one member on one source line are both reported: a closure written on its maker's line is a
// function of its own, and two kinds of report (a change, given by a cast that takes const away) in one function.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
template <typename t_CMap> void fg_Visit(t_CMap &_Map) { _Map.f_Clear(); } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
void fg_Keep(CMap *_p);
static CMap const &fg_Pick(CState const &_A, CState const &_B, int _n) { return _n > 0 ? fg_Pick(_B, _A, _n - 1) : _A.m_Items; }

struct CD3 : CPhaseActor
{
	NMib::NContainer::TCMap<int, CState> mp_States;
	CState mp_A, mp_B;
	CD3 *mp_pOther = nullptr;
	// The closure is a function of its own: both reports.
	void f_D3() { mp_States[1].m_Items.f_Clear(); [this] { fg_Visit(mp_States); }(); } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// Another actor's removal and the own map given by a cast that takes const away (through a summary), one line.
	void f_V1() { mp_pOther->mp_A.m_Items.f_Clear(); fg_Keep(const_cast<CMap *>(&fg_Pick(mp_A, mp_B, 2))); } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
};
