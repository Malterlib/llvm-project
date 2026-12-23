// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure written at a reference parameter declared DMibReturnsPart() or DMibForwardsArgument, whatever is done with the result: judged where it is given while the body of the callee isn't for every such parameter (R252).
#include "mal250-closure-own-root.h"
#ifndef DMibForwardsArgument
#define DMibForwardsArgument [[clang::annotate("malterlib-forwards-argument")]]
#endif
struct CFn { void const *m_p = nullptr; CFn() = default; template <typename F> CFn(DMibKeepsArgument F const &_f) : m_p(&_f) {} }; inline CFn g_F;
template <typename F> F &&fg_N1(DMibReturnsPart() F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); }
template <typename F> F &&fg_Same(DMibReturnsPart() F &&_f) { return static_cast<F &&>(_f); }
template <typename F> F const &fg_Give(DMibReturnsPart() F const &_f) { return _f; }
template <typename F> F fg_Val(DMibReturnsPart() F _f) { return _f; }
template <typename F> void fg_Run1(DMibRunsGivenFunctionInPlace F const &_f) { _f(); }
void a01() { CD L; (void)fg_N1([&] { g_n = L.m_V; })(); } // W kept, run at once
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CD L; (void)fg_Same([&] { g_n = L.m_V; })(); } // W the right callee too
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CD L; auto r = fg_Give([&] { g_n = L.m_V; }); r(); } // W the right callee too, a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CD L; auto r = fg_N1([&] { g_n = L.m_V; }); r(); } // W kept, a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CD L; fg_Run1(fg_N1([&] { g_n = L.m_V; })); } // W kept, run in place
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CD L; fg_Run1(fg_Same([&] { g_n = L.m_V; })); } // W the right callee too
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CD L; auto const &r = fg_Give([&] { g_n = L.m_V; }); (void)r; } // W the right callee too, a reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CD L; auto r = fg_Val([&] { g_n = L.m_V; }); r(); } // C by value
void a09() { CD L; (void)fg_Val([&] { g_n = L.m_V; })(); } // C by value, run at once
void a10() { CD L; auto l = [&] { g_n = L.m_V; }; fg_N1(l)(); } // by name: not told here
void a11() { CD L; auto k = [&] { fg_N1([&] { g_n = L.m_V; })(); }; k(); } // nested, of the outer function: not told here
void a12() { (void)fg_N1([] { g_n = 1; })(); } // C nothing captured
template <typename F> F &&fg_FN(DMibForwardsArgument F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); }
template <typename F> F &&fg_FS(DMibForwardsArgument F &&_f) { return static_cast<F &&>(_f); }
void b01() { CD L; (void)fg_FN([&] { g_n = L.m_V; })(); } // W kept, run at once
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b02() { CD L; (void)fg_FS([&] { g_n = L.m_V; })(); } // W the right callee too
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b03() { CD L; fg_FN([&] { g_n = L.m_V; }); } // W kept, dropped
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04() { CD L; fg_FS([&] { g_n = L.m_V; }); } // W the right callee too
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
