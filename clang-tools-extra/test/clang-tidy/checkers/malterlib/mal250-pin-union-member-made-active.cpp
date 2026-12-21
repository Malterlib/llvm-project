// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Making another member of the union that holds a holder active ends the holder: a holder event (R56, B2).
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
union UAny { UAny() {} ~UAny() {} CState m_State; int m_n; CMap *m_p; };
struct CTagged { CTagged() {} ~CTagged() {} union { CState m_State; int m_n; }; int m_Tag = 0; };
union UPlain { int m_n; float m_x; };
struct CApp : CPhaseActor
{
	UAny mp_Any;
	CTagged mp_Tagged;
	UPlain mp_Plain;
	void f_11() { (void)mp_Any.m_State.m_Items.f_FindEqual(1); mp_Tagged.m_Tag = 1; mp_Plain.m_x = 1; } // C [5.5.2] nothing else made active, or no holder
	void f_12() { UAny Local; Local.m_n = 1; } // C [5.3.9] own storage
	DMibActorPhase(Destroy) void fp_1() { mp_Any.m_n = 1; mp_Tagged.m_n = 1; } // C [5.5.2]
};
