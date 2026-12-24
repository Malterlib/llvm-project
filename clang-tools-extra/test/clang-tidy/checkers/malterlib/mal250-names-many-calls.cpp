// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -I %S/Inputs
// What the calls of a helper give its parameter is one list, asked once whether it names a collection: a long one that names none, one that names some only at its end, and lists that lead to each other, asked from either side.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
using CM = NMib::NContainer::TCMap<int, int>;
extern bool g_a, g_b;
template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
template <typename F> void fg_Late(F &&_f);
struct CA : CActor {
	DMibActorEntries(Destroy) CM mp_A;
	CM mp_N, mp_N2, mp_N3, mp_N4;
	CM *mp_pV = nullptr;
	void a01() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, &mp_N); fg_In([&] { p->f_Clear(); }); fg_Late([p] { p->f_Clear(); }); } // C names none
	void a02() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, &mp_A); fg_Late([p] { p->f_Clear(); }); } // W the last one
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void a03() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, &mp_A); fg_In([&] { p->f_Clear(); }); } // C declared for the phase
	void a04() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, g_a ? &mp_N : (g_b ? &mp_N2 : &mp_A)); mp_pV = p; } // W in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:197: warning: 'mp_A' is declared to lose entries only in Destroy, but it is stored here into 'mp_pV', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a05() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, q); h(q, p); h(q, &mp_A); fg_Late([p] { p->f_Clear(); }); } // W through each other
// CHECK-MESSAGES: :[[@LINE-1]]:185: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void a06() { CM *p = nullptr, *q = nullptr; auto h = [&](CM *&_r, CM *_s) { _r = _s; }; h(q, &mp_N); h(q, &mp_N2); h(q, &mp_N3); h(q, &mp_N4); h(p, q); h(q, p); fg_Late([p] { p->f_Clear(); }); fg_Late([q] { q->f_Clear(); }); } // C through each other, none
	void a07() { auto h = [&](auto &_r, auto _s) { _r = _s; }; auto i = mp_N.f_GetIterator(), j = mp_N.f_GetIterator(); h(j, mp_N.f_GetIterator()); h(j, mp_N2.f_GetIterator()); h(j, mp_N3.f_GetIterator()); h(j, mp_N4.f_GetIterator()); h(i, mp_N.f_GetIterator()); fg_Late([i]() mutable { i.f_Remove(); }); } // C iterators, none
	void a08() { auto h = [&](auto &_r, auto _s) { _r = _s; }; auto i = mp_N.f_GetIterator(), j = mp_N.f_GetIterator(); h(j, mp_N.f_GetIterator()); h(j, mp_N2.f_GetIterator()); h(j, mp_N3.f_GetIterator()); h(j, mp_N4.f_GetIterator()); h(i, mp_A.f_GetIterator()); fg_Late([i]() mutable { i.f_Remove(); }); } // W iterators
// CHECK-MESSAGES: :[[@LINE-1]]:270: warning: 'mp_A' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void a09() { auto h = [&](auto &_r, auto _s) { _r = _s; }; auto i = mp_N.f_GetIterator(), j = mp_N.f_GetIterator(); h(j, mp_N.f_GetIterator()); h(j, mp_N2.f_GetIterator()); h(j, mp_N3.f_GetIterator()); h(j, mp_N4.f_GetIterator()); h(i, mp_A.f_GetIterator()); fg_In([&] { i.f_Remove(); }); } // C iterators, declared for the phase
};
