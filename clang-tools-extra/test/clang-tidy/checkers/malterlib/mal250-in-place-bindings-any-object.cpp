// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What a closure in place names when some of its bindings can't be told, or are of another object: a value that can't be told is
// of any object, so the authority of a phase function isn't enough (3.3.3, 5.3.10); a value reaches the closure on every way the
// function's control flow has, by the engine's own graph (2.1.2). A parameter of the phase function itself is an object it was
// given (5.3.4, 5.3.5), as when written directly. W: reported, C: clean.
#include "mal250-in-place-std.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
void fg_Do();
bool fg_B();
struct CA;
extern CA *g_pOther;
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CA *mp_pOther;
	DMibActorPhase(Destroy) void fp_o1() { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l((fg_Do(), mp_pOther->mp_M)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o2() { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(mp_pOther->mp_M = CMap()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'mp_M' is declared to lose entries only in Destroy, but it is assigned here without the authority of those pha{{.*}}
	DMibActorPhase(Destroy) void fp_o3() { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); auto &x = (fg_Do(), g_pOther->mp_M); l(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o4() { CMap &r1 = g_pOther->mp_M; CMap &r2 = r1; CMap &r3 = r2; CMap &r4 = r3; CMap &r5 = r4; CMap &r6 = r5; CMap &r7 = r6; CMap &r8 = r7; CMap &r9 = r8; CMap &r10 = r9; auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(r10); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:228: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o5(int x) { CMap *p = &g_pOther->mp_M; switch (x) { case 1: fg_Do(); p = &mp_M; break; case 2: { auto l = [&] { p->f_Clear(); }; l(); } } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o6(int x) { CMap *p = &g_pOther->mp_M; switch (x) { case 0: fg_Do(); p = &mp_M; [[fallthrough]]; default: auto l = [&] { p->f_Clear(); }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o7() { CMap *p = &g_pOther->mp_M; auto l = [&] { p->f_Clear(); }; l(); p = &mp_M; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_o8() { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(*(fg_B() ? &g_pOther->mp_M : &mp_M)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_p1() { CMap *p = &g_pOther->mp_M; p = &mp_M; auto l = [&] { p->f_Clear(); }; l(); } // C replaced
	DMibActorPhase(Destroy) void fp_p2() { CMap *p = &g_pOther->mp_M; goto x; x: p = &mp_M; auto l = [&] { p->f_Clear(); }; l(); } // C
	DMibActorPhase(Destroy) void fp_p3(int n) { CMap *p = &g_pOther->mp_M; for (;;) { if (n) p = &mp_M; auto l = [&] { p->f_Clear(); }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_p4() { CMap *p = &g_pOther->mp_M; try { fg_Do(); p = &mp_M; } catch (...) { } auto l = [&] { p->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_p5() { CMap *p = &g_pOther->mp_M; if (fg_B() && (p = &mp_M)) { } auto l = [&] { p->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_p6() { CMap *p = &g_pOther->mp_M; if (p = &mp_M; fg_B()) { } auto l = [&] { p->f_Clear(); }; l(); } // C
	DMibActorPhase(Destroy) void fp_p7() { CMap *p = &mp_M; auto l = [&] { p->f_Clear(); }; auto s = [&] { p = &g_pOther->mp_M; }; s(); l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_p9() { CMap *p = &mp_M; auto l = [p] { p->f_Clear(); }; p = &g_pOther->mp_M; l(); } // C taken before
	DMibActorPhase(Destroy) void fp_q1() { CMap *p = &mp_M; int a[2] = {}; for (int i : a) { auto l = [&] { p->f_Clear(); }; l(); p = &g_pOther->mp_M; } } // W back edge
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_q2() { CMap *p = &mp_M; try { p = &g_pOther->mp_M; fg_Do(); p = &mp_M; } catch (...) { auto l = [&] { p->f_Clear(); }; l(); } } // W thrown between
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void fp_q3() { CMap *p = &g_pOther->mp_M; int a[2] = {}; for (int i : a) { p = &mp_M; auto l = [&] { p->f_Clear(); }; l(); } } // C
	DMibActorPhase(Destroy) void fp_r1(CA &_o) { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l((fg_Do(), _o.mp_M)); } // C an object it was given
	void f_r2(CA &_o) { auto l = [&](CMap &r) { r.f_Clear(); }; l((fg_Do(), _o.mp_M)); } // W no phase
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
};
