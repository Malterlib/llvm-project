// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
void f_1(TCActor<CTarget> _Actor) { (void)_Actor(static_cast<FRun>(&CTarget::f_Run), &gc_D).f_Call(); } // C [4.2.1] verified, and proven
void f_2(TCActor<CTarget> _Actor) { (void)_Actor((FRun)&CTarget::f_Run, &gc_D).f_Call(); } // C [4.2.1] a C-style cast
void f_3(TCActor<CTarget> _Actor) { _Actor.f_BindByValue<static_cast<FRun>(&CTarget::f_Run)>(&gc_D).f_DiscardResult(); } // C [4.2.1]
void f_4(TCActor<CTarget> _Actor) { _Actor.f_Bind<static_cast<FRun>(&CTarget::f_Run)>(&gc_D).f_DiscardResult(); } // C [4.2.1]
void f_21(TCActor<CTarget> _Actor) { CD Local; (void)_Actor(static_cast<FRun>(&CTarget::f_Run), &Local).f_Call(); } // W [4.2.1] the overload's parameter
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'_p'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'_p'{{.*}}
void f_22(TCActor<CTarget> _Actor) { CD Local; _Actor.f_BindByValue<static_cast<FRun>(&CTarget::f_Run)>(&Local).f_DiscardResult(); } // W [4.2.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'_p'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'_p'{{.*}}
