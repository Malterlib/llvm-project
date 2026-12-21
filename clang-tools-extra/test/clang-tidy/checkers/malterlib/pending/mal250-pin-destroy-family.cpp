// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// The whole destroy family ends what it is given, and the construct family makes it again: each call is a holder event on the
// argument's own type, in every spelling. (N1; ruling R57.) The bodies are a system header's, judged nowhere.
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp : CPhaseActor
{
	CState mp_State;
	CState mp_States[2];
	DMibActorEntries(Destroy) CMap mp_M;
	int mp_Ints[2] = {};
	void f_2() { std::destroy(&mp_State, &mp_State + 1); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_3() { std::destroy(mp_States, mp_States + 2); } // W [5.5.9] each of a range
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_4() { std::destroy_n(mp_States, 2); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_5() { std::ranges::destroy_at(&mp_State); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_6() { std::ranges::destroy(mp_States, mp_States + 2); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_7() { std::ranges::destroy_n(mp_States, 2); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_9() { std::ranges::construct_at(&mp_State); } // W [5.5.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Items{{.*}}
	void f_14() { std::destroy(&mp_M, &mp_M + 1); } // W [5.1.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
	void f_15() { std::destroy_n(&mp_M, 1); } // W [5.1.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
	void f_16() { std::ranges::destroy_at(&mp_M); } // W [5.1.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}it is ended{{.*}}
	DMibActorPhase(Destroy) void fp_4() { std::destroy(&mp_M, &mp_M + 1); std::destroy_n(&mp_M, 1); std::ranges::destroy_at(&mp_M); } // C [5.1.3]
};
