// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
	void f_5(int *_p) { std::for_each(_p, _p, [&](int) -> CMap & { return mp_M; })(1).f_Clear(); } // W [3.3.4] the callable given back, called
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	DMibActorPhase(Destroy) void fp_1() { std::invoke([&]() -> CMap & { return mp_M; }).f_Clear(); std::invoke_r<CMap &>([&]() -> CMap & { return mp_M; }).f_Clear(); } // C [3.3.4]
	DMibActorPhase(Destroy) void fp_2() { std::apply([&](int) -> CMap & { return mp_M; }, std::CTuple1<int>{1}).f_Clear(); std::visit([&](auto &&) -> CMap & { return mp_M; }, 1).f_Clear(); } // C [3.3.4]
	void f_11() { (void)std::invoke([&]() -> CMap & { return mp_M; }).f_FindEqual(1); (void)std::visit([&](auto &&) -> CMap & { return mp_M; }, 1).f_FindEqual(1); } // C [3.3.4] only read
};
