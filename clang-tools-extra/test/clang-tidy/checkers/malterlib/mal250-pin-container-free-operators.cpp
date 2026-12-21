// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// An operator that is no member of the container and declares nothing is a call with a boundary at its parameter: the kinds of
// operators are known of the container's own functions only (R56, B3).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
bool operator == (CMap &_Map, int _n);
bool operator < (CMap const &_Map, int _n);
CMap &operator << (CMap &_Map, int _n);
CMap &operator += (CMap &_Map, int _n);
void operator >> (DMibActorEntries(Destroy) CMap &_Map, int _n);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_1() { (void)(mp_M == 1); } // W [5.4.10] a comparison by name says nothing outside the class
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator==', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator==', whose parameter {{.*}}
	void f_2() { mp_M << 1; } // W [5.4.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator<<', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator<<', whose parameter {{.*}}
	void f_3() { mp_M += 1; } // W [5.4.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator+=', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator+=', whose parameter {{.*}}
	DMibActorPhase(Destroy) void fp_1() { mp_M << 1; } // W [5.4.10] a lost annotation in the phase too
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator<<', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator<<', whose parameter {{.*}}
	void f_11() { (void)(mp_M < 1); } // C [5.4.10] a const view
	void f_12() { mp_M >> 1; } // C [5.4.10] its parameter declares it
};
