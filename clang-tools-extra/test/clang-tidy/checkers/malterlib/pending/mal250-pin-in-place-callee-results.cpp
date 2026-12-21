// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// What the standard's functions of InPlaceCallees give back is built in: of std::invoke, std::apply, std::invoke_r and std::visit
// the callable's result, of std::for_each the callable (R56, B14).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-pin-callees.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_1() { std::invoke([&]() -> CMap & { return mp_M; }).f_Clear(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
	void f_2() { std::apply([&](int) -> CMap & { return mp_M; }, std::CTuple1<int>{1}).f_Clear(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
	void f_3() { std::visit([&](auto &&) -> CMap & { return mp_M; }, 1).f_Clear(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
	void f_4() { std::invoke_r<CMap &>([&]() -> CMap & { return mp_M; }).f_Clear(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
};
