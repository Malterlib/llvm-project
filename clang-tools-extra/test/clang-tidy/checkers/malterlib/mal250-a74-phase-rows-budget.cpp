// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=UNDER -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on, malterlib-actor-phase.PhaseWorkBudget: 117}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=OVER -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on, malterlib-actor-phase.PhaseWorkBudget: 116}}" -- -I %S/Inputs

// Assignment 74 (the phase rows' budget): a function whose solve with the phase rows passes the budget (the options
// PhaseWorkBudget and PhasePlaceBudget: the work the solver counts, the places it makes) is refused for the phase rule
// ("not analysed"); the walk's reports of it stay (the default, `union`). The program reduced from the blocker of
// Assignment 73 (audit 4's usab edit of DistributedTrust_TrustedActors): a tree's slot taken as a link (`(CLink *)&m_pRoot`,
// as intrusive trees do), inside an entry of a followed collection, descended in a loop through a summarized function: each
// round of the fixpoint steps the slot's member once more by value, a place one step deeper, so the solve never ends
// whatever the program's size (its work grows with the cube of the places made: 100,000 / 1,000,000 / 10,000,000 /
// 100,000,000 for 107 / 230 / 495 / 1,064 places). f_Bounded descends twice: judged at its work (117), refused one under.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

struct CLink { CLink *m_Next[2] = {}; };
struct CTree
{
	CLink *m_pRoot = nullptr;
	// The slot taken as a link (its m_Next[0] is the slot itself): the slot of the child in direction _iDir.
	static CLink **fs_Descend(CLink *&_pSlot, int _iDir)
	{
		CLink *pAsLink = reinterpret_cast<CLink *>(&_pSlot);
		return &pAsLink->m_Next[_iDir];
	}
};
struct CState { CTree m_Tree; };

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CState> mp_States;

	void f_Walk(int _n)
	{
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = &pState->m_Tree.m_pRoot;
		for (int i = 0; i < _n; ++i)
			ppSlot = CTree::fs_Descend(*ppSlot, i & 1);
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'f_Walk' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
// CHECK-MESSAGES-UNDER: :[[@LINE-2]]:13: warning: 'f_Walk' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
// CHECK-MESSAGES-OVER: :[[@LINE-3]]:13: warning: 'f_Walk' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
		mp_States.f_Clear(); // W (the walk's report: refused by the rows, the walk's reports stay)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
	}

	void f_Bounded()
	{
// CHECK-MESSAGES-OVER: :[[@LINE-1]]:2: warning: 'f_Bounded' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = CTree::fs_Descend(pState->m_Tree.m_pRoot, 0);
		ppSlot = CTree::fs_Descend(*ppSlot, 1);
		mp_States.f_Clear(); // W (judged at its work; refused one under)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES-UNDER: :[[@LINE-2]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
	}
};
