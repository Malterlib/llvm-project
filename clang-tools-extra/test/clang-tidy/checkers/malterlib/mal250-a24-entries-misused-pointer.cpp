// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 24: a pointer to a data member declared DMibActorEntriesOf is
// reported where it is taken also when the annotation is a misuse (reported
// at the member; it credits nothing), as the old engine has it (the probes'
// copy of mal250-entries-of-shapes.cpp:217).
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; };
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct TCNotIntrusive { using value_type = T; T *f_Pop(); };

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCNotIntrusive<CEntry> mp_Free;
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive collection, but its class {{.*}}
	void f()
	{
		auto pFree = &CApp::mp_Free; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to 'mp_Free', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), is taken here{{.*}}
		(void)pFree;
	}
};
