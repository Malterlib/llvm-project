// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure written at a reference parameter declared DMibReturnsPart(), the result dropped: judged at the call while the body of the callee isn't for every such parameter (R252), the right callee too.
#include "mal250-closure-own-root.h"
#ifndef DMibForwardsArgument
#define DMibForwardsArgument [[clang::annotate("malterlib-forwards-argument")]]
#endif
struct CFn { void const *m_p = nullptr; CFn() = default; template <typename F> CFn(DMibKeepsArgument F const &_f) : m_p(&_f) {} }; inline CFn g_F; inline void const *g_v; void fg_KeepAny(DMibKeepsArgument void const *_p);
template <typename F> F const &fg_C1(DMibReturnsPart() F const &_f) { g_F = CFn(_f); return _f; } // ? implicit copy, a global
template <typename F> F const &fg_C2(DMibReturnsPart() F const &_f, CFn &o_f) { o_f = CFn(_f); return _f; } // ? an out argument
template <typename F> F const &fg_C3(DMibReturnsPart() F const &_f) { g_v = &_f; return _f; } // ? the address
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_f' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
template <typename F> F const &fg_C4(DMibReturnsPart() F const &_f) { fg_KeepAny(&_f); return _f; } // ? a keeping call
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_f' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
template <typename F> F const &fg_C5(DMibReturnsPart() F const &_f, void const *&o_p) { o_p = &_f; return _f; } // ? the address, out
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_f' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
template <typename F> F &&fg_N1(DMibReturnsPart() F &&_f) { g_F = CFn(_f); return static_cast<F &&>(_f); } // ? not const
template <typename F> F &&fg_N3(DMibReturnsPart() F &&_f) { g_v = &_f; return static_cast<F &&>(_f); } // ? not const, address
template <typename F> F &&fg_N4(DMibReturnsPart() F &&_f) { fg_KeepAny(&_f); return static_cast<F &&>(_f); } // ? not const, a keeping call
template <typename F> F fg_V1(DMibReturnsPart() F _f) { static F s_f = _f; return _f; } // ? by value, copied
CD const &fg_D1(DMibReturnsPart() CD const &_f) { g_F = CFn(_f); return _f; } // ? no template
CD const &fg_D3(DMibReturnsPart() CD const &_f) { g_v = &_f; return _f; } // ? no template, address
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_f' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void a01() { CD L; fg_C1([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CD L; fg_C2([&] { g_n = L.m_V; }, g_F); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CD L; fg_C3([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CD L; fg_C4([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CD L; fg_C5([&] { g_n = L.m_V; }, g_v); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CD L; fg_N1([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CD L; fg_N3([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CD L; fg_N4([&] { g_n = L.m_V; }); } // ? call
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CD L; fg_V1([&] { g_n = L.m_V; }); } // ? call
void a10() { CD L; fg_D1(L); } // ? call, an object
void a11() { CD L; auto l = [&] { g_n = L.m_V; }; fg_N1(l); } // ? call by name
