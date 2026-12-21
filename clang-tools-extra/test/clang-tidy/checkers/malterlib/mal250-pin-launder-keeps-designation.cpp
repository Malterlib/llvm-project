// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// std::launder and __builtin_launder give their argument back, for every rule; std::start_lifetime_as doesn't keep the
// designation (R56, B6).
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CD { int m_V = 0; };
struct CBox { CD m_D; };
inline CD g_D;
void fg_Need(DMibStaticStorage CD const *_p);
CD *f_21(DMibReturnsPart() CBox &_b) { return std::launder(&g_D); } // W [2.4.1] of something else
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:47: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CD *f_22(DMibReturnsPart() CBox &_b) { return std::start_lifetime_as<CD>(&_b.m_D); } // W [2.4.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:47: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
void f_23() { CD Local; fg_Need(std::launder(&Local)); } // W [2.4.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	void f_2() { (void)std::launder(&mp_State)->m_Items.f_FindEqual(1); } // C [2.4.1]
	void f_22() { std::launder(&mp_State)->m_Items.f_Clear(); } // W [2.4.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_23() { *std::launder(&mp_State) = CState(); } // W [2.4.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
};
