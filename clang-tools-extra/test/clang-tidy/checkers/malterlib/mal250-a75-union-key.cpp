// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 75, the coordinator's decisions on the definition audit (D3) and on the seventh review: the `union` mode's
// key is the kind of the report (a change, given away, a removal nothing verifies the cleared pointers at), the member,
// the source line and the innermost function declaration: a closure written on its maker's line is a function of its
// own, its second defect on that line is kept. Two reports of one kind about one member on one line of one function show
// as one (accepted: the second shows when the first is fixed).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
template <typename t_CMap> void fg_Visit(t_CMap &_Map) { _Map.f_Clear(); }
void fg_Keep(CMap *_p);
static CMap const &fg_Pick(CState const &_A, CState const &_B, int _n) { return _n > 0 ? fg_Pick(_B, _A, _n - 1) : _A.m_Items; }

struct CD3 : CPhaseActor
{
	NMib::NContainer::TCMap<int, CState> mp_States;
	CState mp_A, mp_B;
	CD3 *mp_pOther = nullptr;
	// The closure is a function of its own: both reports.
	void f_D3() { mp_States[1].m_Items.f_Clear(); [this] { fg_Visit(mp_States); }(); } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but is changed here in 'f_D3'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	// The same kind, member and line in one function: shown once (another actor's removal, the walk's; the own one
	// through a summary, the rows').
	void f_V1() { mp_pOther->mp_A.m_Items.f_Clear(); fg_Keep(const_cast<CMap *>(&fg_Pick(mp_A, mp_B, 2))); } // W twice in the default (another actor's removal; the own map given by a cast that takes const away); the union showed it once
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but is changed here in 'f_V1'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'm_Items' is given here by non-const reference or pointer to 'fg_Keep'{{.*}}
};
