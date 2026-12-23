// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// What the closed list of cleared lifetimes leaves: what is given isn't a local's; a closure variable kept beside another variable; and a temporary that ends in the run.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CObj { void f_Get() const; }; TCFuture<int> S();
template <typename F> struct TCHold { template <typename G> TCHold(DMibKeepsArgument G &&_g) : m_f(_g) {} F m_f; }; template <typename F> TCHold(F) -> TCHold<F>;
template <typename F> struct TCExpr { F m_f; TCExpr(DMibKeepsArgument F _f) : m_f(_f) {} }; template <typename F> TCExpr<F> fg_Expr(DMibReturnsPart() F _f) { return TCExpr<F>(_f); }
struct CT { int m = 0;
	void c01() { int const *p = nullptr; auto l = [&](int const &x) { p = &x; }; l(m); g_Dispatch / [p]() -> TCFuture<int> { co_await S(); co_return *p; }; } // W the object's member, by a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
	void c03() { int const *p = nullptr; auto l = [&](int const *x) { p = x; }; l(&m); g_Dispatch / [p]() -> TCFuture<int> { co_await S(); co_return *p; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'x' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates i{{.*}}
};
void b12(CT &_c) { int const *p = nullptr; auto l = [&](int const &q) { p = &q; }; l(_c.m); g_Dispatch / [p]() -> TCFuture<int> { co_await S(); co_return *p; }; } // W a caller's object
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'q' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
void h01(CObj &_Root) { auto l1 = [&]() -> CObj * { return &_Root; }; static auto s_H = TCHold([&] { (void)(*l1()).f_Get(); }); (void)s_H; } // W the closure variable
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'l1' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument,{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: 'l1' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void n01() { int V = 3; auto f = [&](int x) { return x + V; }; auto g = [&](int x) { (void)fg_Expr([&]() { return f(x); }); }; g(1); } // C a temporary that ends in the run
