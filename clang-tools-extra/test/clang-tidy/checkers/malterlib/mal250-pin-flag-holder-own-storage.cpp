// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A flag holder that is the function's own storage may be assigned, ended and made again (N9); on any other each
// is reported, at the call for a function of the destroy family.
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
struct CFlagged { DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false; };
struct CApp : CPhaseActor
{
	CFlagged mp_Flags;
	void f_4() { CFlagged Local; std::destroy_at(&Local); std::construct_at(&Local); } // C [8.3.3]
	void f_11() { mp_Flags = CFlagged(); } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:16: warning: assigning the object overwrites 'm_bDestroyed', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:16: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:16: warning: assigning the object overwrites 'm_bDestroyed', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely{{.*}}
	void f_12() { std::destroy_at(&mp_Flags); } // W [8.3.3] judged at the call
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by a function declared to end it here (names r{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by a function declared to end it here (names r{{.*}}
	void f_13() { std::construct_at(&mp_Flags); } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:34: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a function declared to make an object {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:34: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a function declared to make an object {{.*}}
};
