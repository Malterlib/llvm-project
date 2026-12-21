// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_1() { mp_Any.m_n = 1; } // W [5.5.2] assigned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_2() { mp_Tagged.m_n = 1; } // W [5.5.2] of an anonymous union
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_3() { new (&mp_Any.m_n) int(1); } // W [5.5.2] made there
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_4() { mp_Any.m_p = nullptr; } // W [5.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_5() { auto &r = mp_Any; r.m_n = 1; } // W [5.5.2] through a reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
};
