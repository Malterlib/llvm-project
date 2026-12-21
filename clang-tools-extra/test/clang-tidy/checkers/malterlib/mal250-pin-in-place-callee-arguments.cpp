// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
	void f_3() { std::invoke([](CState &_State) { _State.m_Items.f_Clear(); }, mp_State); } // W [3.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	DMibActorPhase(Destroy) void fp_3() { std::invoke([](CState &_State) { _State.m_Items.f_Clear(); }, *mp_pOther); } // W [3.3.3] any object
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:73: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_12() { CMap Local; std::invoke([](CMap &_Map) { _Map.f_Clear(); }, Local); } // C [3.3.3] own storage
};
