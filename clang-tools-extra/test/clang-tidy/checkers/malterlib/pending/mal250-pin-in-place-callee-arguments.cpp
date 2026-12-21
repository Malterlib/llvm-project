// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A function of InPlaceCallees that hands its arguments on to the callable (std::invoke, std::invoke_r) binds the callable's
// parameters to them, so its body is judged with what it is given (R58 (b)).
#include "malterlib-actor-phase.h"
#include "mal250-pin-callees.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	CState *mp_pOther = nullptr;
	void f_1() { std::invoke([](CMap &_Map) { _Map.f_Clear(); }, mp_M); } // W [3.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
	void f_2() { std::invoke_r<void>([](CMap &_Map) { _Map.f_Clear(); }, mp_M); } // W [3.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
	DMibActorPhase(Destroy) void fp_1() { std::invoke([](CMap &_Map) { _Map.f_Clear(); }, mp_M); } // C [3.3.3] the own object's collection
	DMibActorPhase(Destroy) void fp_2() { std::invoke([](CState &_State) { _State.m_Items.f_Clear(); }, mp_State); } // C [3.3.3]
	void f_11() { std::invoke([](CMap &_Map) { (void)_Map.f_FindEqual(1); }, mp_M); } // C [3.3.3] only read
};
