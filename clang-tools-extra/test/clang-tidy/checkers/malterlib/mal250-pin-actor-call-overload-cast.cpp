// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// In an actor call a cast that only selects an overload of the member function it names is looked through (R31), in each form:
// the selected overload's parameters are read, and nothing is lost at that conversion.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
struct CTarget : CActor
{
	int f_Run(DMibStaticStorage CD const *_p);
	int f_Run(int _n);
	int f_Only(DMibStaticStorage CD const *_p);
};
using FRun = int (CTarget::*)(CD const *);
void f_5(TCActor<CTarget> _Actor) { (void)_Actor(&CTarget::f_Only, &gc_D).f_Call(); } // C [4.2.1] without a cast
void f_23(TCActor<CTarget> _Actor) { CD Local; (void)_Actor(&CTarget::f_Only, &Local).f_Call(); } // W [4.2.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_24() { FRun p = static_cast<FRun>(&CTarget::f_Run); (void)p; } // W [4.4.4] no actor call: a pointer to it is formed
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:43: warning: a pointer to 'f_Run', which has a parameter declared to point to what has static storage duration (DMibStaticStorage), can call it with what{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:43: warning: a pointer to 'f_Run', which has a parameter declared to point to what has static storage duration (DMibStaticStorage), can call it with what{{.*}}
