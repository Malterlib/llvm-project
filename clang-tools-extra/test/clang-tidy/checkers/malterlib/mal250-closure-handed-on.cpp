// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// A closure in place handed to what runs it by its address or by a move, whose result nothing declares: the closure leaves (R169 (a)); and one that a static variable holds.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CE { int m_V = 0; }; using CMap = TCMap<int, CE>; inline TCFunction<void ()> g_f;
template <typename F> decltype(auto) fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> decltype(auto) fg_InPlacePointer(DMibRunsGivenFunctionInPlace F *_f) { return (*_f)(); }
struct A : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_L; DMibActorEntryCleared(mp_L) CE *mp_p = nullptr;
	void a02() { auto l1 = [&]() mutable -> CMap & { return mp_L; }; auto &r = fg_InPlace(NMib::fg_Move(l1)); r.f_Clear(); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void a03() { auto l1 = [&]() mutable -> CMap & { return mp_L; }; auto &r = fg_InPlacePointer(&l1); r.f_Clear(); } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void a06() { auto l1 = [&]() -> CMap & { return mp_M; }; fg_InPlace(NMib::fg_Move(l1)).f_Clear(); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'operator()', which doesn't dec{{.*}}
	void a07() { auto l1 = [&]() -> CMap & { return mp_M; }; fg_InPlacePointer(&l1).f_Clear(); } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'operator()', which doesn't dec{{.*}}
	void a08() { auto l1 = [&] { mp_p = nullptr; }; l1(); fg_InPlacePointer(&l1); } // C gives nothing
	void b01() { static auto s_f1 = [&, &c = mp_L]() mutable { c.f_Clear(); }; (void)s_f1; mp_p = nullptr; } // W used at any time later
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void b02() { auto f1 = [&, &c = mp_L]() mutable { c.f_Clear(); }; (void)f1; mp_p = nullptr; } // C never runs
};
