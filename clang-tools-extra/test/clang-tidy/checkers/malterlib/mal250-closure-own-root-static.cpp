// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): a store of static storage in a closure beside another defect of the same declaration in the expression that calls it.
#include "mal250-closure-own-root.h"
typedef char const *TV; inline constexpr char gc_C = 'x'; void fg_Need(DMibStaticStorage TV _p); void fg_Need2(DMibStaticStorage TV _p, int); extern bool g_b2; bool fg_B(); template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } int fg_Num(int);
void a01() { TV v = &gc_C; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W control: a step, alone
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}; l(); }
void a02() { TV v = &gc_C; char L = 0; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W a step, beside another defect of the same parameter
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	fg_Need(l() ? &L : nullptr); // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
void a03() { TV v = &gc_C; char L = 0; auto l = [&]() -> TV {
	TV w = v; ++w; fg_Need(w); // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return &L; };
	fg_Need(l()); // W the local it gives
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
void a04() { TV v = &gc_C; char L = 0; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	};
	fg_Need(&L), l(); // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
void a05() { TV v = &gc_C; char L = 0; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	};
	fg_Need(&L); // W a local, a statement of its own
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	l(); }
void a06() { TV v = &gc_C; char L = 0; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	fg_Need(&L); // W a local, beside it in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}; l(); }
void a07() { TV v = &gc_C; char L = 0; auto l = [&] {
	auto m = [&] {
	TV w = v; ++w; fg_Need(w); // W a step in the inner one
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	fg_Need(m() ? &L : nullptr); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}; l(); }
void a08() { TV v = &gc_C; char L = 0; auto l = [&] {
	TV w = v; ++w; fg_Need(w); // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	if (fg_B()) fg_Need(&L + l()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
void a09() { TV v = &gc_C; char L = 0; fg_Run([&] {
	TV w = v; ++w; fg_Need(w); // W a step, given in place
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	fg_Need(&L); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}); }
void a10() { TV v = &gc_C; char L = 0; auto l = [&](TV q) {
	fg_Need(q); // W the stepped one, by the second call
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	};
	l(&gc_C);
	TV w = v; l(++w); }
void a11() { TV v = &gc_C; char L = 0; auto l = [&](TV q) {
	fg_Need(q); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	TV w = v; ++w; fg_Need(l(w) ? &L : nullptr); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
struct CS { DMibStaticStorage TV m_p = nullptr; int m_n = 0; };
void b01() { CS s; TV v = &gc_C; auto l = [&] {
	s.m_p = &v[1]; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	}; l(); }
void b02() { CS s; TV v = &gc_C; char L = 0; auto l = [&] {
	s.m_p = &v[1]; // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	return 1; };
	s.m_p = l() ? &L : nullptr; // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	}
