// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BUDGET %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.PhaseWorkBudget: 1}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ALONE %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs -DCAST

// The rules are independent (the thirteenth review's X2, X3). BUDGET: a default argument whose solve with the phase
// rows passes the phase rule's budget is refused for the phase rule only (the refusal names it alone); every other
// rule judges the functions applying it as without the phase rule. ALONE: a cast that takes const away whose operand
// traces to no declaration is left to malterlib-cast-away-const only when that check runs (its option Enabled and
// named among the checks): run alone, malterlib-actor-phase reports it.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
#ifndef CAST
struct CD { int m_Value = 0; };
inline CD g_D;
void fg_Need(DMibStaticStorage CD *_p);
int fg_Look(TCMap<int, int> &_M);
struct CApp;
inline CApp *g_pApp = nullptr;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	DMibSetInConstructor int mp_Fixed = 0;
	static void f_D(CApp &_A, int _x = fg_Look(g_pApp->mp_Items));
// CHECK-MESSAGES-BUDGET: :[[@LINE-1]]:32: warning: '_x' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget (the option PhaseWorkBudget); nothing in it is verified or credited (DMibActorEntries) [malterlib-actor-phase]
	void f_2() { CD Local; fg_Need(&Local); f_D(*this); } // W
// CHECK-MESSAGES-BUDGET: :[[@LINE-1]]:18: warning: 'f_2' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget (the option PhaseWorkBudget); nothing in it is verified or credited (DMibActorEntries) [malterlib-actor-phase]
// CHECK-MESSAGES-BUDGET: :[[@LINE-2]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is{{.*}}
	void f_4() { mp_Fixed = 1; f_D(*this); } // W
// CHECK-MESSAGES-BUDGET: :[[@LINE-1]]:15: warning: 'f_4' is not analysed by the malterlib checks because it uses code whose solve exceeds the phase rule's work budget (the option PhaseWorkBudget); nothing in it is verified or credited (DMibActorEntries) [malterlib-actor-phase]
// CHECK-MESSAGES-BUDGET: :[[@LINE-2]]:15: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor){{.*}}
};
#else
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV const *fg_ConstSlot();
void f_1(char const *_pLocal) { *const_cast<TV *>(fg_ConstSlot()) = _pLocal; } // W
// CHECK-MESSAGES-ALONE: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't{{.*}}
#endif
