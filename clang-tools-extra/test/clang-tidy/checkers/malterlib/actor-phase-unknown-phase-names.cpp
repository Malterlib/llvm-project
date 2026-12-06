// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A name in a phase annotation that names no phase (not Destroy, StopApp or
// Owner) is a misuse, reported once at the written declaration: it is ignored,
// so the declaration says less than it was written to (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"

struct CEntry
{
	int m_Value = 0;
};

struct CApp : CActor
{
	DMibActorEntries(Destroy, Started) NMib::NContainer::TCMap<int, CEntry> mp_Started; // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'mp_Started' is declared DMibActorEntries with 'Started', which names no {{.*}}
	DMibActorEntries(Destory) NMib::NContainer::TCMap<int, CEntry> mp_Misspelled; // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Misspelled' is declared DMibActorEntries with 'Destory', which names no {{.*}}
	DMibActorEntries(Destroy, StopApp, Owner) NMib::NContainer::TCMap<int, CEntry> mp_All; // C
	DMibActorEntries(destroy) NMib::NContainer::TCMap<int, CEntry> mp_Lower; // C names are compared in any case
	DMibActorEntries() NMib::NContainer::TCMap<int, CEntry> mp_None; // C no phase at all
	DMibActorPhaseFlag(Started) bool mp_bStarted = false; // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_bStarted' is declared DMibActorPhaseFlag with 'Started', which names no {{.*}}

	DMibActorPhase(Destory) void fp_Destroy(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'fp_Destroy' is declared DMibActorPhase with 'Destory', which names no {{.*}}
	DMibActorPhase(Destroy, Init, Later) void fp_Two(); // W both names
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'fp_Two' is declared DMibActorPhase with 'Init', which names no {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'fp_Two' is declared DMibActorPhase with 'Later', which names no {{.*}}
	DMibActorPhase(StopApp) void fp_Stop(); // C
	DMibActorPhaseEntry(Started) void f_Start(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_Start' is declared DMibActorPhaseEntry with 'Started', which names no {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'f_Start' is declared DMibActorPhaseEntry, which only the framework's {{.*}}
	DMibActorPhaseGuard(Destroy, Stoping) int f_Guard(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'f_Guard' is declared DMibActorPhaseGuard with 'Stoping', which names no {{.*}}
};

// A template: reported once, at the pattern, whether or not it is instantiated.
template <typename t_CValue>
struct TCApp : CActor
{
	DMibActorEntries(Destroy, Started) NMib::NContainer::TCMap<int, t_CValue> mp_Entries; // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_Entries' is declared DMibActorEntries with 'Started', which names no {{.*}}
	DMibActorPhase(Destory) void fp_Destroy() {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'fp_Destroy' is declared DMibActorPhase with 'Destory', which names no {{.*}}
};
template struct TCApp<CEntry>;
