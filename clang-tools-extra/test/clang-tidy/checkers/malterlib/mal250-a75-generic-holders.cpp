// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ROWS -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 75 item 1: the holder classes generic code is generic in are ONE set for its body (genericRoot) and its
// callers (genericCallee): of a listed container or an owner, the classes of its elements too. A listed container's own
// member function, instantiated with a holder class as its element, is generic code in it: its body is exempt, the
// lists decide at the user's call (the fourth audit's usab edit of DistributedTrust_TrustedActors reported
// `TCMap::f_GetIterator`'s `return *this;` inside the framework's header).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

struct CState { DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> m_Items; };

template <typename t_CMap> void fg_Visit(t_CMap &_Map) { _Map.f_Clear(); }

template <typename t_CKey, typename t_CValue>
t_CKey *NMib::NContainer::TCMap<t_CKey, t_CValue>::f_FindSmallestKey()
{
	fg_Visit(*this); // C (the container's own code, generic in CState: judged at the user's call, by the lists)
	return nullptr;
}

struct CApp : CPhaseActor
{
	NMib::NContainer::TCMap<int, CState> mp_States;

	void f_Lookup()
	{
		(void)mp_States.f_FindSmallestKey(); // C (the lists: a lookup)
	}

	void f_Given()
	{
		fg_Visit(mp_States); // W (generic code given the holders, at the user's call)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:3: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	}
};
