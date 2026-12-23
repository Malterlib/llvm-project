// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure given to what gives it back, the result held by a local that ends before it, or by one of the run (R269). 7, 8: right as worded, on every head.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
// Test_Core_Dll.cpp:197 / :261 and SQL_DatabaseSchema.hpp:1473 cut down, no headers.
#define A(x) [[clang::annotate(x)]]
struct CT { void *m_p; CT(); CT(CT &&); ~CT(); template <typename F> static CT fs_Part(A("malterlib-returns-part") F &&_f); template <typename F> static CT fs_None(F &&_f); void f_Clear(); };
template <typename F> struct TCH { F m_f; }; void fg_Own(void *);
template <typename F> CT CT::fs_Part(A("malterlib-returns-part") F &&_f) { CT r; r.m_p = new TCH<F>{_f}; return r; }
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'fs_Part' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not{{.*}}
template <typename F> CT CT::fs_None(F &&_f) { CT r; r.m_p = new TCH<F>{_f}; return r; }
void fg_U(int); struct CE { int m_i; void f_S(); };
void fg_1() { CE E; auto f = [&] { E.f_S(); }; auto t = CT::fs_Part(f); t.f_Clear(); } // C 1: a named closure, the result a later local, a function
void fg_2() { auto k = [] { CE E; auto f = [&] { E.f_S(); }; auto t = CT::fs_Part(f); t.f_Clear(); }; k(); } // C 2: the same in a closure (a test suite's body)
void fg_3() { auto k = [] { CE E; auto f = [&] { E.f_S(); }; auto t = CT::fs_Part(f); auto t1 = CT::fs_Part(f); }; k(); } // C 3: given twice
void fg_4() { auto k = [] { CE E; auto t = CT::fs_Part([&] { E.f_S(); }); }; k(); } // C 4: written there
void fg_5() { auto k = [] { CE E; auto f = [&] { E.f_S(); }; CT t[2]; auto g = [&] { auto u = CT::fs_Part(f); }; g(); }; k(); } // C 5: given inside another closure
void fg_6() { auto k = [] { CE E; auto t = CT::fs_Part([&] { E.f_S(); }); t.f_Clear(); }; k(); } // C 6: written there, used later
template <typename F> void fg_Each(A("malterlib-runs-given-function-in-place") F &&_f, CE const &_a, CE const &_b) { _f(_a, _b); }
void fg_7(CE const &_a, CE const &_b) { int const *p = nullptr; fg_Each([&](CE const &_x, CE const &_y) { ([&] { if (p) fg_U(*p); p = &_x.m_i; }(), [&] { if (p) fg_U(*p); p = &_y.m_i; }()); }, _a, _b); } // W 7: the closure's parameter in an outer local pointer, twice nested (SQL :1473)
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:176: warning: '_y' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_8(CE const &_a, CE const &_b) { int const *p = nullptr; fg_Each([&](CE const &_x, CE const &_y) { if (p) fg_U(*p); p = &_x.m_i; }, _a, _b); } // W 8: once nested
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
using NMib::NContainer::TCVector; struct CR { int m_i; ~CR(); void f_U() const; }; struct CS { char *m_p; CS(char const *); CS(CS const &); ~CS(); };
struct CTh { void *m_p; CTh(); CTh(CTh &&); CTh(CTh const &); CTh &operator = (CTh const &); CTh &operator = (CTh &&); ~CTh(); template <typename F> static CTh fs_P(DMibReturnsPart() F &&_f, CS const &_n, int _i = 0); template <typename F> static CTh fs_Q(DMibReturnsPart() F &&_f); void f_Clear(); };
template <typename F> struct TCHo { F m_f; }; template <typename F> CTh CTh::fs_P(F &&_f, CS const &_n, int _i) { CTh r; r.m_p = new TCHo<F>{_f}; return r; } template <typename F> CTh CTh::fs_Q(F &&_f) { CTh r; r.m_p = new TCHo<F>{_f}; return r; }
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'fs_P' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:244: warning: 'fs_Q' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
void v1() { CR R; auto f = [&] { TCVector<CTh> V; for (int i = 0; i < 8; ++i) { V.f_Insert(CTh::fs_P([&, i](int *) { R.f_U(); return i; }, "a")); } V.f_Clear(); }; f(); } // C as it is
void v2() { CR R; auto f = [&] { TCVector<CTh> V; V.f_Insert(CTh::fs_Q([&] { R.f_U(); })); V.f_Clear(); }; f(); } // C no other parameter
void v3() { CR R; auto f = [&] { TCVector<CTh> V; V.f_Insert(CTh::fs_Q([&] { R.f_U(); })); }; f(); } // C no clear
void v4() { CR R; auto f = [&] { CTh t = CTh::fs_P([&] { R.f_U(); }, "a"); }; f(); } // C a local
void v5() { CR R; auto f = [&] { TCVector<CTh> V; V[0] = CTh::fs_P([&] { R.f_U(); }, "a"); }; f(); } // C an element
inline TCVector<CTh> g_V; void v6() { CR R; auto f = [&] { g_V.f_Insert(CTh::fs_P([&] { R.f_U(); }, "a")); }; f(); } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void v7() { CR R; TCVector<CTh> V; auto f = [&] { V.f_Insert(CTh::fs_P([&] { R.f_U(); }, "a")); }; f(); } // W of the function around: told by nothing here
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void v8() { CR R; auto f = [&] { TCVector<CTh> V; V.f_Insert(CTh::fs_P([&] { R.f_U(); }, "a")); g_V = NMib::fg_Move(V); }; f(); } // W moved out
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
struct CU { void *m_p; CU(); CU(CTh &&_t); CU(CU const &); CU(CU &&); CU &operator = (CU &&); ~CU(); void f_Clear(); };
void v9() { CR R; auto f = [&] { TCVector<CU> V; V.f_Insert(CTh::fs_P([&] { R.f_U(); }, "a")); V.f_Clear(); }; f(); } // C converted on the way
void va() { CR R; auto f = [&] { TCVector<CU> V; V[0] = CTh::fs_P([&] { R.f_U(); }, "a"); }; f(); } // C converted, an element
inline CU g_U; void vb() { CR R; auto f = [&] { g_U = CTh::fs_P([&] { R.f_U(); }, "a"); }; f(); } // W converted, a global
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
