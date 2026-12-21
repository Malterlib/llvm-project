// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A key that is default-made is no fresh key: it proves nothing, and a removal it reaches is reported (R56, B15).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStr::CStr;
using CKeyMap = NMib::NContainer::TCMap<CStr, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CKeyMap mp_O;
	void f_1() { DMibActorEntryKey(mp_O) CStr Key; mp_O.f_Remove(Key); } // W [5.7.8] default-made
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_O{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_O{{.*}}
	void f_3(bool _b) { DMibActorEntryKey(mp_O) CStr Key; if (_b) { Key = fg_RandomID(mp_O); mp_O[Key]; } mp_O.f_Remove(Key); } // W [5.7.8] on one way
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_O{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_O{{.*}}
};
