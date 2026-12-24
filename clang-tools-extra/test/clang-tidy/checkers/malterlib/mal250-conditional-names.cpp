// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -I %S/Inputs
// The arms of a conditional are asked for the names of a collection, those of a second one in the same question too: they aren't a list that is kept, which is known again by its address.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
using CM = NMib::NContainer::TCMap<int, int>;
extern bool g_a, g_b, g_c;
inline CM *g_pV;
template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
template <typename F> void fg_Late(F &&_f);
struct CA : CActor {
	DMibActorEntries(Destroy) CM mp_A;
	CM mp_N;
	CM mp_N2;
	CM *mp_pV = nullptr;
	DMibActorPhase(Destroy) void a01() { CM *p = g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A); fg_In([&] { p->f_Clear(); }); } // C declared for the phase, nested
	DMibActorPhase(Destroy) void a02() { auto l = [&]() -> CM * { return g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A); }; l()->f_Clear(); } // C declared for the phase, given back
	DMibActorPhase(Destroy) void a03() { auto i = g_a ? mp_N.f_GetIterator() : (g_b ? mp_N2.f_GetIterator() : mp_A.f_GetIterator()); fg_In([&] { i.f_Remove(); }); } // C declared for the phase, an iterator, nested
	DMibActorPhase(Destroy) void a04() { CM *p = g_a ? (g_b ? &mp_N2 : &mp_A) : &mp_N; fg_In([&] { p->f_Clear(); }); } // C declared for the phase, nested first
	DMibActorPhase(Destroy) void a05() { auto l = [&]() -> CM * { return g_a ? (g_b ? &mp_N2 : &mp_A) : &mp_N; }; l()->f_Clear(); } // C declared for the phase, given back
	DMibActorPhase(Destroy) void a06() { auto i = g_a ? (g_b ? mp_N2.f_GetIterator() : mp_A.f_GetIterator()) : mp_N.f_GetIterator(); fg_In([&] { i.f_Remove(); }); } // C declared for the phase, an iterator, nested first
	DMibActorPhase(Destroy) void a07() { CM *p = g_c ? &mp_N : &mp_N2; if (g_a) p = g_b ? &mp_N : &mp_A; fg_In([&] { p->f_Clear(); }); } // C declared for the phase, two that reach one read
	DMibActorPhase(Destroy) void a08() { auto i = g_c ? mp_N.f_GetIterator() : mp_N2.f_GetIterator(); if (g_a) i = g_b ? mp_N.f_GetIterator() : mp_A.f_GetIterator(); fg_In([&] { i.f_Remove(); }); } // C declared for the phase, two, iterators
	void a09() { CM *p = g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A); fg_Late([p] { p->f_Clear(); }); } // W, nested
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a10() { auto l = [&]() -> CM * { return g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A); }; g_pV = l(); } // W, given back
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'mp_A' is declared to lose entries only in Destroy, but it is bound here to 'g_pV', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a11() { auto i = g_a ? mp_N.f_GetIterator() : (g_b ? mp_N2.f_GetIterator() : mp_A.f_GetIterator()); fg_Late([i]() mutable { i.f_Remove(); }); } // W, an iterator, nested
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a12() { CM *p = g_a ? (g_b ? &mp_N2 : &mp_A) : &mp_N; fg_Late([p] { p->f_Clear(); }); } // W, nested first
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a13() { auto l = [&]() -> CM * { return g_a ? (g_b ? &mp_N2 : &mp_A) : &mp_N; }; g_pV = l(); } // W, given back
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'mp_A' is declared to lose entries only in Destroy, but it is bound here to 'g_pV', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a14() { auto i = g_a ? (g_b ? mp_N2.f_GetIterator() : mp_A.f_GetIterator()) : mp_N.f_GetIterator(); fg_Late([i]() mutable { i.f_Remove(); }); } // W, an iterator, nested first
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a15() { CM *p = g_c ? &mp_N : &mp_N2; if (g_a) p = g_b ? &mp_N : &mp_A; fg_Late([p] { p->f_Clear(); }); } // W, two that reach one read
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a16() { auto i = g_c ? mp_N.f_GetIterator() : mp_N2.f_GetIterator(); if (g_a) i = g_b ? mp_N.f_GetIterator() : mp_A.f_GetIterator(); fg_Late([i]() mutable { i.f_Remove(); }); } // W, two, iterators
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a17() { auto l = [&](CM *&_r) { _r = g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A); }; l(mp_pV); } // W left in a member, nested
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_A' is declared to lose entries only in Destroy, but it is stored here into 'mp_pV', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: 'mp_A' is declared to lose entries only in Destroy, but a closure called here leaves a changeable view of it where the body doesn't follow it (names rule N1d)
	void a18() { auto l = [&](CM *&_r) { _r = g_a ? (g_b ? &mp_N2 : &mp_A) : &mp_N; }; l(mp_pV); } // W left in a member, nested first
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_A' is declared to lose entries only in Destroy, but it is stored here into 'mp_pV', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: 'mp_A' is declared to lose entries only in Destroy, but a closure called here leaves a changeable view of it where the body doesn't follow it (names rule N1d)
};
