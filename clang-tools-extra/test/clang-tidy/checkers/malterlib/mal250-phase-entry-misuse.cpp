// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase annotations where they are misuses (audit-phase-1 F8, design-entries-3 N6): DMibActorPhaseEntry on a
// function that isn't the framework's entry function of the phase (a member function of the class that holds the
// phase's flag, DMibActorPhaseFlag: the prelude's CPhaseActor::fp_DestroyInternal and CDistributedAppActor::f_StopApp)
// credits nothing; DMibActorEntries on a static member or a variable; a phase annotation written twice with different
// phases.

#include "malterlib-actor-phase.h"

namespace NPhaseEntryMisuse
{
	using CMap = NMib::NContainer::TCMap<int, int>;

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;

		DMibActorPhaseEntry(Destroy) void f_MyDestroy() // W: begins no phase of its own
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'f_MyDestroy' is declared DMibActorPhaseEntry, which only the framework's function that begins a phase is{{.*}}
		{
			mp_Map.f_Clear(); // W: credited nothing, so a normal function
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}

		DMibActorPhase(Destroy) void f_Destroy()
		{
			mp_Map.f_Clear(); // C
		}

		DMibActorEntries(Destroy) static CMap ms_Map; // W [impl85: a misuse at the declaration, the coordinator's decision: the phases are an object's]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'ms_Map' is a static member: DMibActorEntries needs a member of an object, whose phases it names; it credits nothing [malterlib-actor-phase]

		void f_Local()
		{
			DMibActorEntries(Destroy) CMap Local; // C [switch R3 section 10]
			Local.f_Clear();
		}

		DMibActorEntries(Destroy) DMibActorEntries(StopApp) CMap mp_Twice; // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Twice' is declared DMibActorEntries twice with different phases (Destroy and StopApp){{.*}}
		DMibActorEntries(Destroy) DMibActorEntries(Destroy) CMap mp_Same; // C: the same phases

		DMibActorPhase(Destroy) DMibActorPhase(StopApp) void f_TwicePhase(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'f_TwicePhase' is declared DMibActorPhase twice with different phases (Destroy and StopApp){{.*}}
	};

	// A class that holds the flag of its own phase may begin it.
	struct COwnPhase : NMib::NConcurrency::CActor
	{
		DMibActorPhaseFlag(Destroy) bool mp_bClosing = false;
		DMibActorEntries(Destroy) CMap mp_Map;

		DMibActorPhaseEntry(Destroy) void f_Close() // C
		{
			mp_bClosing = true;
			mp_Map.f_Clear(); // C
		}
	};
}
