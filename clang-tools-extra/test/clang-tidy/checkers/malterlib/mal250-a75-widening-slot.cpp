// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 75 (the seventh review's A2, recorded): a slot of an array taken as the class the array is a member of
// reaches past the slot's own object; where a member recurs on a place of the same class the phase rows collapse it to
// its first place, which holds what every element of the array was given. What can't be told apart is reported: the
// clearing below is reported though it reaches mp_Plain. (The widening can't make a miss: the collapsed place is a
// summary, its loads see everything it holds.)
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CArr { CMap *m_p[4] = {}; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CMap mp_Plain;
	void f_X2()
	{
		CArr Arr; Arr.m_p[1] = &mp_Items; Arr.m_p[3] = &mp_Plain; // W (the store)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_X2'{{.*}}
		auto *pAs = reinterpret_cast<CArr *>(&Arr.m_p[2]);
		pAs->m_p[1]->f_Clear(); // reported: can't be told from Arr.m_p[1]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_X2'{{.*}}
	}
	void f_X2Plain()
	{
		CArr Arr; Arr.m_p[1] = &mp_Items; Arr.m_p[3] = &mp_Plain; // W (the store)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_X2Plain'{{.*}}
		Arr.m_p[3]->f_Clear(); // C
	}
};
