// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A flag holder that is the function's own storage may be assigned, ended and made again (N9); on any other each
// is reported, at the call for a function of the destroy family.
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
struct CFlagged { DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false; };
struct CApp : CPhaseActor
{
	CFlagged mp_Flags;
	void f_1() { CFlagged Local = mp_Flags; Local = CFlagged(); } // C [8.3.3] a local copy assigned
	void f_2() { CFlagged Local; Local = mp_Flags; } // C [8.3.3] assigned from the member
	void f_3(CFlagged _Given) { _Given = CFlagged(); } // C [8.3.3] a parameter by value
	void f_5() { CFlagged Local; CFlagged *p = &Local; *p = CFlagged(); } // C [8.3.3] through a pointer to it
};
