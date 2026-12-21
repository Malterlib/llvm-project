// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The whole destroy family ends what it is given, and the construct family makes it again: each call is a holder event on the
// argument's own type, in every spelling. (N1; ruling R57.) The bodies are a system header's, judged nowhere.
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp : CPhaseActor
{
	CState mp_State;
	CState mp_States[2];
	DMibActorEntries(Destroy) CMap mp_M;
	int mp_Ints[2] = {};
	void f_1() { std::destroy_at(&mp_State); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:31: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authorit{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:31: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authorit{{.*}}
	void f_8() { std::construct_at(&mp_State); } // W [5.5.9] made again
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a function declared to make an object there here w{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a function declared to make an object there here w{{.*}}
	void f_10() { mp_State.~CState(); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
	void f_11() { (&mp_State)->CState::~CState(); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
	void f_12() { using T = CState; auto &r = mp_State; r.~T(); } // W [5.5.9] through an alias and a reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own obje{{.*}}
	void f_13() { std::destroy_at(&mp_M); } // W [5.1.3] the collection itself
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'mp_M' is declared to lose entries only in Destroy, but it is ended by a function declared to end it here without the authority of those pha{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'mp_M' is declared to lose entries only in Destroy, but it is ended by a function declared to end it here without the authority of those pha{{.*}}
	void f_17() { std::destroy_at(std::addressof(mp_State)); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:32: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authorit{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:32: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authorit{{.*}}
	DMibActorPhase(Destroy) void fp_1() { std::destroy_at(&mp_State); std::construct_at(&mp_State); std::destroy(mp_States, mp_States + 2); std::destroy_n(&mp_State, 1); } // C [5.5.9]
	DMibActorPhase(Destroy) void fp_2() { std::ranges::destroy_at(&mp_State); std::ranges::construct_at(&mp_State); std::ranges::destroy_n(mp_States, 2); } // C [5.5.9]
	DMibActorPhase(Destroy) void fp_3() { std::destroy_at(&mp_M); std::construct_at(&mp_M); } // C [5.1.3]
	void f_21() { CState Local; std::destroy(&Local, &Local + 1); std::construct_at(&Local); std::ranges::destroy_at(&Local); std::ranges::construct_at(&Local); } // C [5.3.9] own storage
	void f_22() { std::destroy(mp_Ints, mp_Ints + 2); std::destroy_n(mp_Ints, 2); } // C [5.5.9] no holder
};
