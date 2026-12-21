// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A phase that has begun never ends, so a holder of its flag that is replaced, moved out or ended is reported in every function,
// also in one of the phases, but on the function's own storage and in a constructor or the destructor on its own object (R55 C1).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CFlags { DMibActorPhaseFlag(Destroy) bool m_bDone = false; int m_n = 0; };
struct CApp : CPhaseActor
{
	CFlags mp_Flags;
	DMibActorPhaseFlag(Destroy) bool mp_bDone = false;
	DMibActorPhase(Destroy) void fp_1() { mp_Flags = CFlags(); } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:40: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:40: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:40: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
	DMibActorPhase(Destroy) void fp_2() { CFlags Taken = fg_Move(mp_Flags); (void)Taken; } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:55: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:55: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags) [malterlib-actor-phase]
	DMibActorPhase(Destroy) void fp_3() { mp_Flags.~CFlags(); } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is ended here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:40: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:40: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is ended here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:40: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
	DMibActorPhase(Destroy) void fp_4(CFlags const &_Other) { mp_Flags = _Other; } // W [8.3.3] a copy of another's
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:60: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:60: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:60: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
	void f_1() { mp_Flags = CFlags(); } // W [8.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:15: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:15: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:15: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
	DMibActorPhase(Destroy) void fp_12() { mp_Flags.m_bDone = true; mp_Flags.m_n = 1; mp_bDone = true; } // C [8.3.1] set
};
