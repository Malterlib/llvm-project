// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): known false reports: their direct form is clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-in-place-std.h"
using namespace NMib::NConcurrency; using CMap = NMib::NContainer::TCMap<int, int>; bool fg_B(); extern int const *g_p; struct CD { int m_V = 0; }; struct CEnt { int m_i; }; using CList = NMib::NContainer::TCMap<int, CEnt>;
#define PH DMibActorPhase(Destroy) void
struct CA : CPhaseActor { DMibActorEntries(Destroy) CMap mp_M; CMap *mp_ap[2]; CMap *mp_pPlain; CMap *mp_apB[2]; CA *mp_pOther;
	PH q01(CA &_o) { auto g = [](CA &a) -> CMap & { return a.mp_M; }; auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(g(_o)); } // ? q07
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	PH q02(CA &_o) { _o.mp_M.f_Clear(); } // ? direct
	PH q03(CA &_o) { auto g = [](CA &a) -> CMap & { return a.mp_M; }; g(_o).f_Clear(); } // ? half
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	PH q04(CA &_o) { auto l = [&](CMap &r) { r.f_Clear(); }; l(_o.mp_M); } // ? one call
	PH q05(CA &_o) { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); } // ? own only
	PH q06(CA &_o) { CMap &r = _o.mp_M; r.f_Clear(); } // ? a name
	PH q07(CA &_o) { auto g = [](CA &a) -> CMap & { return a.mp_M; }; auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(g(*this)); } // ? own twice
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	PH t01() { auto l = [&](CMap *r) { r->f_Clear(); }; l(&mp_M); l(mp_ap[1]); } // ? t08
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	PH t02() { mp_ap[1]->f_Clear(); } // ? direct
	PH t03() { CMap *r = &mp_M; r->f_Clear(); r = mp_ap[1]; r->f_Clear(); } // ? direct, one name
	PH t04() { auto l = [&](CMap *r) { r->f_Clear(); }; l(&mp_M); l(mp_pPlain); } // ? no array
	PH t05() { auto l = [&](CMap *r) { r->f_Clear(); }; l(mp_ap[1]); } // ? alone
	PH t06() { auto l = [&](CMap *r) { r->f_Clear(); }; l(&mp_M); } // ? alone
	void t07() { mp_ap[0] = &mp_M; } // ? the pointer given it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into 'mp_ap', which doesn't declare {{.*}}
	void t08() { mp_ap[1]->f_Clear(); } // ? out of the phase
};
struct CP : CPhaseActor { CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr;
	void d01() { auto l = [this] { mp_L.f_Remove(1); }; mp_p = nullptr; l(); } // ? d41
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d02() { mp_p = nullptr; mp_L.f_Remove(1); } // ? direct
	void d03() { mp_p = nullptr; auto l = [this] { mp_L.f_Remove(1); }; l(); } // ? cleared before it is made
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d04() { auto l = [this] { mp_p = nullptr; mp_L.f_Remove(1); }; l(); } // ? in it
	void d05() { auto l = [this] { mp_L.f_Remove(1); }; l(); } // ? never
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d06() { auto l = [this] { mp_L.f_Remove(1); }; mp_p = nullptr; mp_p = mp_L.f_FindEqual(1); l(); } // ? set again
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d07() { auto l = [this] { mp_L.f_Remove(1); }; mp_p = nullptr; l(); mp_p = mp_L.f_FindEqual(1); l(); } // ? the second call
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d08() { auto l = [this] { mp_L.f_Remove(1); }; if (fg_B()) mp_p = nullptr; l(); } // ? on one way
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void d09() { auto l = [this] { mp_L.f_Remove(1); }; l(); mp_p = nullptr; } // ? after
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
};
