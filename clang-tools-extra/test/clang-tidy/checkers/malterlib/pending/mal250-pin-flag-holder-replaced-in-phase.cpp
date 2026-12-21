// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A phase that has begun never ends, so a holder of its flag that is replaced, moved out or ended is reported in every function,
// also in one of the phases, but on the function's own storage and in a constructor or the destructor on its own object (R55 C1).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CFlags { DMibActorPhaseFlag(Destroy) bool m_bDone = false; int m_n = 0; };
struct CApp : CPhaseActor
{
	CFlags mp_Flags;
	DMibActorPhaseFlag(Destroy) bool mp_bDone = false;
	CApp() { mp_Flags = CFlags(); } // C [8.3.3] the constructor, on its own object
	~CApp() { mp_Flags = CFlags(); } // C [8.3.3]
	DMibActorPhase(Destroy) void fp_11() { CFlags Local; Local = CFlags(); } // C [8.3.3] own storage
};
