// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// What the closure captures decides: something of the body it is written in (R252).
#include "mal250-closure-own-root.h"
inline TCFunction<void ()> g_fA; struct CFn { void const *m_p = nullptr; CFn() = default; template <typename F> CFn(DMibKeepsArgument F const &_f) : m_p(&_f) {} }; inline CFn g_F;
template <typename F> F &&fg_N1(DMibReturnsPart() F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); }
template <typename F> F const &fg_Give(DMibReturnsPart() F const &_f) { return _f; }
struct CP { DE CMap mp_M; CMap mp_L; int m_n = 0;
	void a01() { fg_N1([this] { mp_M.f_Clear(); }); } // W the collection
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void a02() { fg_N1([&] { ++m_n; }); } // C a number
	void a03() { CD L; auto k = [&] { fg_N1([&] { g_n = L.m_V; }); }; k(); } // C nested, of the outer function
	void a04() { auto k = [&] { CD L; fg_N1([&] { g_n = L.m_V; }); }; k(); } // W nested, its own
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void a05() { CD L; auto *p = &L; fg_N1([p] { g_n = p->m_V; }); } // W a pointer by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void a06() { CD L; fg_N1([L] { g_n = L.m_V; }); } // C a copy
	void a07(CD const &_d) { fg_N1([&] { g_n = _d.m_V; }); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
	void a08() { CD L; (void)fg_N1([&] { g_n = L.m_V; }); } // W void
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void a09() { fg_N1([] { g_n = 1; }); } // C nothing
	void a10() { CD L; (void)fg_N1([&] { g_n = L.m_V; })(); } // W run at once
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void a11() { CD L; auto r = fg_Give([&] { g_n = L.m_V; }); r(); } // W in a local
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void a12() { auto &m = mp_M; fg_N1([&] { m.f_Clear(); }); } // W a name of a collection
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closur{{.*}}
};
