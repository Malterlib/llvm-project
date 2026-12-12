// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 75 (the seventh review's A1): the budget bounds everything the phase rows do for a root, the replay and
// the rules' verification included, through the meter in the values' join and addition and the places' steps
// (CWorkMeter). The a74 shape with eight link fields: refused within a second at the default (before: the solve ended
// under the budget, then the verification's loads ran for minutes uncounted, and the walk's report was lost with them).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CLink { CLink *m_p0 = nullptr; CLink *m_p1 = nullptr; CLink *m_p2 = nullptr; CLink *m_p3 = nullptr; CLink *m_p4 = nullptr; CLink *m_p5 = nullptr; CLink *m_p6 = nullptr; CLink *m_p7 = nullptr; };
struct CTree { CLink *m_pRoot = nullptr;
	static CLink **fs_Descend0(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p0; }
	static CLink **fs_Descend1(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p1; }
	static CLink **fs_Descend2(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p2; }
	static CLink **fs_Descend3(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p3; }
	static CLink **fs_Descend4(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p4; }
	static CLink **fs_Descend5(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p5; }
	static CLink **fs_Descend6(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p6; }
	static CLink **fs_Descend7(CLink *&_pSlot) { CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot); return &pAsLink->m_p7; }
};
struct CState { CTree m_Tree; DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items; };
struct CApp : CPhaseActor {
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CState> mp_States;
	void f_Walk(int _n) {
		CState *pState = mp_States.f_FindEqual(1); CLink **ppSlot = &pState->m_Tree.m_pRoot;
		for (int i = 0; i < _n; ++i) switch (i % 8) {
		case 0: ppSlot = CTree::fs_Descend0(*ppSlot); break;
		case 1: ppSlot = CTree::fs_Descend1(*ppSlot); break;
		case 2: ppSlot = CTree::fs_Descend2(*ppSlot); break;
		case 3: ppSlot = CTree::fs_Descend3(*ppSlot); break;
		case 4: ppSlot = CTree::fs_Descend4(*ppSlot); break;
		case 5: ppSlot = CTree::fs_Descend5(*ppSlot); break;
		case 6: ppSlot = CTree::fs_Descend6(*ppSlot); break;
		case 7: ppSlot = CTree::fs_Descend7(*ppSlot); break;
		}
// (Refused where the work passes the budget, inside the loop.)
// CHECK-MESSAGES: :{{2[6-9]|3[0-4]}}:{{[0-9]+}}: warning: 'f_Walk' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
		mp_States.f_Clear(); // W (the walk's, in the union)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
	}
};
