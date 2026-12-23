// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): two removals of one collection, in the closure and at its call.
#include "mal250-closure-own-root.h"
bool fg_B(); int fg_TakeN(CMap &_m, int _n); int fg_LookN(CMap const &_m, int _n); template <typename F> int fg_RunN(DMibRunsGivenFunctionInPlace F &&_f); template <typename F> int fg_With(CMap &_m, DMibRunsGivenFunctionInPlace F &&_f); struct CS { DE CMap m_Items; };
struct CApp : CPhaseActor { DE CMap mp_M; CS mp_S; CApp *mp_pO; DMibActorEntryCleared(mp_M) CEntry *mp_pC = nullptr;
	void a01() { auto l = [&](CMap const &r) {
		const_cast<CMap &>(r).f_Clear(); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; }; l(mp_M); } // ?
	void a02() { auto l = [&](CMap const &r) {
		const_cast<CMap &>(r).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; };
		fg_TakeN(mp_M, l(mp_M)); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	void a03() { auto l = [&](CMap const &r) {
		const_cast<CMap &>(r).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; };
		mp_M.f_Remove(l(mp_M)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	void a04() { auto l = [&] {
		auto const &r = mp_M; const_cast<CMap &>(r).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rul{{.*}}
		return 1; };
		mp_M.f_Remove(l()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	DMibActorPhase(Destroy) void a05(CApp &_o) { auto g = [](CApp &a) -> CMap & { return a.mp_M; }; auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(g(_o)); } // W another's
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	DMibActorPhase(Destroy) void a06(CApp &_o) { auto l = [&](CMap &r) {
		r.f_Clear(); // W for the second call
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; };
		_o.mp_M.f_Remove(l(_o.mp_M)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	void a07() { auto l = [&](int i) {
		mp_M.f_Remove(i); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; };
		mp_M.f_Remove(l(1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	void a08() { auto l = [&] {
		auto *e = mp_M.f_FindEqual(1); mp_M.f_Remove(e); // W mp_pC isn't cleared
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'mp_M' loses an entry here, but 'mp_pC', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
		return 1; }; l(); }
};
