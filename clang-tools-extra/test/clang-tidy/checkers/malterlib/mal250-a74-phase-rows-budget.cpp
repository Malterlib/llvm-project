// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A function the collection rule's earlier implementation refused past its budget (the removed options PhaseWorkBudget
// and PhasePlaceBudget, a configuration error now: mal250-a86-phase-rows-removed-values.cpp): the local rule judges each
// use in the body, with no budget. f_Walk is the program reduced from an audit's edit of DistributedTrust_TrustedActors:
// a tree's slot taken as a link (`(CLink *)&m_pRoot`, as intrusive trees do), inside an entry of a followed collection,
// descended in a loop.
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

	void f_Walk(int _n) // C [switch R5]
	{
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = &pState->m_Tree.m_pRoot;
		for (int i = 0; i < _n; ++i)
			ppSlot = CTree::fs_Descend(*ppSlot, i & 1);
		mp_States.f_Clear(); // W [switch R5: the budget was the earlier implementation's]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}

	void f_Bounded()
	{
		CState *pState = mp_States.f_FindEqual(1);
		CLink **ppSlot = CTree::fs_Descend(pState->m_Tree.m_pRoot, 0);
		ppSlot = CTree::fs_Descend(*ppSlot, 1);
		mp_States.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_States' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
};
