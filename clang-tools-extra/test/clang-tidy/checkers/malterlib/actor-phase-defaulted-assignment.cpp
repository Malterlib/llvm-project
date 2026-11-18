// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A defaulted assignment declared to run only in a phase is checked where it
// is called, like any function of a phase (lost in round 318 of MAL-250, when
// a pointer to a defaulted assignment was checked first, and restored).

#include "malterlib-actor-phase.h"
struct CState
{
	DMibActorPhase(Destroy) CState &operator = (CState const &_Other) = default;
	int m_Value = 0;
};
struct CApp : CPhaseActor
{
	void f_Reset(CState const &_Other)
	{
		mp_State = _Other;
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'operator=' runs only in the Destroy phase of its actor, but{{.*}}
	}
	CState mp_State;
};
