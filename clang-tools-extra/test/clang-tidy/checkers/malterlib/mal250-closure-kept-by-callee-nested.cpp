// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// The closure is written in another one: of a closure called where it is written, the body is part of the body around it (R252); of one that is called later, only what is its own counts (R262). An init capture counts by what its initializer names.
#include "mal250-closure-own-root.h"
#ifndef DMibForwardsArgument
#define DMibForwardsArgument [[clang::annotate("malterlib-forwards-argument")]]
#endif
struct CFn { void const *m_p = nullptr; CFn(); template <typename F> CFn(DMibKeepsArgument F const &_f) : m_p(&_f) {} CFn(CFn const &); CFn &operator = (CFn const &); void f_Run() const; }; inline CFn g_F; bool fg_B();
template <typename F> F &&fg_N1(DMibReturnsPart() F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); } template <typename F> F const &fg_NC(DMibReturnsPart() F const &_f) { g_F = CFn(_f); return _f; } template <typename F> F &&fg_FN(DMibForwardsArgument F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); } template <typename F> F fg_NV(DMibReturnsPart() F _f) { g_F = CFn(_f); return _f; } CFn const &fg_NF(DMibReturnsPart() CFn const &_f);
template <typename F> struct CAg { F m_f; }; template <typename F> CAg<F> const &fg_NA(DMibReturnsPart() CAg<F> const &_a) { g_F = CFn(_a.m_f); return _a; } template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
struct CR { CFn m_f; template <typename F> F &&f_Give(DMibReturnsPart() F &&_f) { m_f = CFn(_f); return static_cast<F &&>(_f); } template <typename F> static F &&fs_Give(DMibReturnsPart() F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); } template <typename F> F &&operator << (DMibReturnsPart() F &&_f) { m_f = CFn(_f); return static_cast<F &&>(_f); } }; inline CR g_R; struct CP { int a; int b; }; CP fg_P();
template <typename F> F &&fg_OK(DMibReturnsPart() F &&_f) { return static_cast<F &&>(_f); } inline int g_x = [] { return 1; }();
void a01() { CD L; [&] { fg_N1([&] { g_n = L.m_V; }); }(); } // W called where written
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CD L; [&] { fg_N1([&] { g_n = L.m_V; }); }.operator()(); } // W by its operator
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CD L; ([&] { fg_N1([&] { g_n = L.m_V; }); })(); } // W parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CD L; [&] { [&] { fg_N1([&] { g_n = L.m_V; }); }(); }(); } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CD L; g_n = [&] { fg_N1([&] { g_n = L.m_V; }); return 1; }(); } // W its value used
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CD L; [&](int i) { fg_N1([&] { g_n = L.m_V; }); }(1); } // W with an argument
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CD L; [&](auto i) { fg_N1([&] { g_n = L.m_V; }); }(1); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CD L; [&] { (void)fg_N1([&] { g_n = L.m_V; }); }(); } // W void
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CD L; [&] { auto r = fg_N1([&] { g_n = L.m_V; }); r(); }(); } // W used
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CD L; [&] { fg_FN([&] { g_n = L.m_V; }); }(); } // W forwards
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CD L; [&] { fg_NC([&] { g_n = L.m_V; }); }(); } // W const
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CD L; [&] { g_R.f_Give([&] { g_n = L.m_V; }); }(); } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CD L; [&] { fg_N1([p = &L] { g_n = p->m_V; }); }(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CD L; [&] { fg_NF([&] { g_n = L.m_V; }); }(); } // W converted
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { CD L; auto k = [&] { [&] { fg_N1([&] { g_n = L.m_V; }); }(); }; k(); } // in one that is named
void a16() { auto k = [&] { CD M; [&] { fg_N1([&] { g_n = M.m_V; }); }(); }; k(); } // W a local of the named one
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17(CD _d) { [&] { fg_N1([&] { g_n = _d.m_V; }); }(); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_d' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
struct CK { int m_n; CK() : m_n([&] { CD L; [&] { fg_N1([&] { g_n = L.m_V; }); }(); return 1; }()) {} }; // W in an initializer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a18() { CD L; auto k = [&] { fg_N1([&] { g_n = L.m_V; }); }; } // never called
void a19() { CD L; TCFunction<void ()> f = [&] { fg_N1([&] { g_n = L.m_V; }); }; f(); } // a function object
void a20() { CD L; g_F = CFn([&] { fg_N1([&] { g_n = L.m_V; }); }); } // W the outer leaves
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { CD L; [&] { fg_OK([&] { g_n = L.m_V; }); }(); } // right, called where written
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b02() { CD L; auto k = [&] { fg_OK([p = &L] { g_n = p->m_V; }); }; k(); } // C right, an init capture
void b03() { CD L; auto k = [&] { fg_OK([&] { g_n = L.m_V; }); }; k(); } // C right
void b04() { CD L; fg_OK([&] { g_n = L.m_V; }); } // right, direct
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b05() { auto k = [&](int n) { fg_OK([c = n] { g_n = c; }); }; k(1); } // C right, a number
struct CPr { int m_a; int m_b; }; inline CD g_L; CD *fg_AnyD(); CD *fg_Of(CD *_p, CD *_q);
void c01() { CD L; [&](this auto &&) { fg_N1([&] { g_n = L.m_V; }); }(); } // silent, R264: explicit object, called where written
void e01() { CD L; [&](this auto &&) { fg_FN([&] { g_n = L.m_V; }); }(); } // silent, R264: forwards
void e02() { CD L; [&](this auto &&, int) { fg_N1([p = &L] { g_n = p->m_V; }); }(1); } // silent, R264: an init capture
void e03() { [&](this auto &&) { CD M; fg_N1([&] { g_n = M.m_V; }); }(); } // W its own local
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c02() { CD L; [&] { CD M; [&] { fg_N1([p = &M] { g_n = p->m_V; }); }(); }(); } // W init capture of the way
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c03() { CD L; auto k = [&] { CD M; fg_N1([p = &M] { g_n = p->m_V; }); }; k(); } // W init capture of its own
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c04() { CD L; auto k = [&] { fg_N1([p = fg_AnyD()] { g_n = p->m_V; }); }; k(); } // names nothing
void c05() { CD L; auto k = [&] { CD M; fg_N1([p = fg_Of(&L, &M)] { g_n = p->m_V; }); }; k(); } // W one of its own
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c06() { fg_N1([p = &g_L] { g_n = p->m_V; }); } // a global
void c07() { fg_N1([p = fg_AnyD()] { g_n = p->m_V; }); } // names nothing, direct
void c08() { CD L; auto k = [q = &L] { fg_N1([p = q] { g_n = p->m_V; }); }; k(); } // an init capture of the closure around
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c09() { CD L; auto k = [q = &L] { fg_N1([q] { g_n = q->m_V; }); }; k(); } // the same, captured
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c10() { CPr P{}; auto [a, b] = P; [&] { fg_N1([&] { g_n = a; }); }(); } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '[a, b]' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
void c11() { CPr P{}; auto [a, b] = P; fg_N1([p = &a] { g_n = *p; }); } // W a binding, init
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '[a, b]' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
void c12() { CD L; fg_N1([p = [&] { return &L; }()] { g_n = p->m_V; }); } // W made by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c13() { CD L; static CD s_L; fg_N1([p = &s_L] { g_n = p->m_V; }); } // a static of the body
void c14() { CD L; int n = [&] { fg_N1([&] { g_n = L.m_V; }); return 1; }(); (void)n; } // W initializes
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
template <typename T> void c15(T) { CD L; [&] { fg_N1([&] { g_n = L.m_V; }); }(); } template void c15(int); // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
template <typename T> void c16(T) { CD L; auto k = [&] { fg_N1([p = &L] { g_n = p->m_V; }); }; k(); } template void c16(int); // a template, named
void c17() { CD L; fg_N1([L] { g_n = L.m_V; }); } // C a copy
void c18() { CD L; fg_N1([n = L.m_V] { g_n = n; }); } // C a number
void c19() { CD L; [&](auto i) { CD M; [&](auto j) { fg_N1([&] { g_n = M.m_V + i; }); }(1); }(1); } // W generic twice
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CMe { CD m_L; void c20() { [&] { fg_N1([this] { g_n = m_L.m_V; }); }(); } }; // this
struct CMf { CD m_L; void c21() { fg_N1([p = this] { g_n = p->m_L.m_V; }); } }; // this, init
