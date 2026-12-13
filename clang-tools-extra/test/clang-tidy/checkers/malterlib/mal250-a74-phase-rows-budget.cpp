// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=UNDER -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on, malterlib-actor-phase.PhaseWorkBudget: 647}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=OVER -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on, malterlib-actor-phase.PhaseWorkBudget: 646}}" -- -I %S/Inputs

// Assignment 74 (the phase rows' budget): a function whose solve with the phase rows passes the budget (the options
// PhaseWorkBudget and PhasePlaceBudget: the work the solver counts, the places it makes) is refused for the phase rule
// ("not analysed"); the walk's reports of it stay (the default, `union`). f_Walk is the program reduced from the
// blocker of Assignment 73 (audit 4's usab edit of DistributedTrust_TrustedActors): a tree's slot taken as a link
// (`(CLink *)&m_pRoot`, as intrusive trees do), inside an entry of a followed collection, descended in a loop through a
// summarized function. Before item 2 every round of the fixpoint stepped the slot's member once more by value, a place
// one step deeper, so the solve never ended whatever the program's size (its work grew with the cube of the places
// made: 100,000 / 1,000,000 / 10,000,000 / 100,000,000 for 107 / 230 / 495 / 1,064 places) and the budget refused it.
// Item 2: a member recurring on a path, by value too (a place taken as another class), is its first occurrence (one
// summary place of the recurring structure): the solve ends, judged at its work (647, measured by bisection in Assignment
// 79: a call the lists say gives an entry gives no `unknown` beside it; 748 after the side branch's fifth commit: a lookup
// the lists say gives an entry gives that entry only, its key no longer joined into its result; 949 before, since
// Assignment 75 counts the verification and every join; 172 before that), refused one under (646).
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
// CHECK-MESSAGES-OVER: :[[@LINE-1]]:7: warning: 'f_Walk' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget {{.*}}
	{
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = &pState->m_Tree.m_pRoot;
		for (int i = 0; i < _n; ++i)
			ppSlot = CTree::fs_Descend(*ppSlot, i & 1);
		mp_States.f_Clear(); // W (judged by both; refused by the rows under the budget)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES-UNDER: :[[@LINE-2]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
	}

	void f_Bounded()
	{
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = CTree::fs_Descend(pState->m_Tree.m_pRoot, 0);
		ppSlot = CTree::fs_Descend(*ppSlot, 1);
		mp_States.f_Clear(); // W (its work is 777 (113 before Assignment 75): judged in every run)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES-UNDER: :[[@LINE-2]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES-OVER: :[[@LINE-3]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but {{.*}}
	}
};
