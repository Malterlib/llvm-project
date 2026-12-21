// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A key that is default-made is no fresh key: it proves nothing, and a removal it reaches is reported (R56, B15).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStr::CStr;
using CKeyMap = NMib::NContainer::TCMap<CStr, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CKeyMap mp_O;
	void f_11() { DMibActorEntryKey(mp_O) CStr Key; Key = fg_RandomID(mp_O); mp_O[Key]; mp_O.f_Remove(Key); } // C [5.7.8] made fresh before
};
