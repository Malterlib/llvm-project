// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A closure in place that keeps a view of what it captured by reference, an init capture too, in something static or global. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NContainer; struct CObj { int f_Get() const; int m_n; CObj *m_pNext; }; struct CIn { CObj m_O; CObj m_a[2]; }; extern bool g_b; inline CObj *g_p; inline CObj const *g_pc; using MP = TCMap<int, CObj *>; using MO = TCMap<int, CObj>;
template <typename F> struct TCHold { F m_f; TCHold(DMibKeepsArgument F const &_f) : m_f(_f) {} ~TCHold() {} }; template <typename F> TCHold<F> fg_Hold(DMibReturnsPart() F const &_f) { return TCHold<F>(_f); }
template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } struct CKeep { CKeep(DMibKeepsArgument CObj const &_o); ~CKeep(); CObj const *m_p; };
void a01() { CObj R; auto l = [&, &c = R] { static auto s_H = fg_Hold([&] { (void)c.f_Get(); }); (void)s_H; }; l(); } // C|W a static holder of a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:71: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a02() { CObj R; auto l = [&, &c = R] { static auto s_H = fg_Hold([&] { (void)c.f_Get(); }); (void)s_H; }; fg_InPl(l); } // C|W given by name
// CHECK-MESSAGES-ON: :[[@LINE-1]]:71: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a03() { CObj R; fg_InPl([&, &c = R] { static auto s_H = fg_Hold([&] { (void)c.f_Get(); }); (void)s_H; }); } // C|W given as written
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a04() { CObj R; auto l = [&] { static auto s_H = fg_Hold([&] { (void)R.f_Get(); }); (void)s_H; }; l(); } // C|W the variable itself captured
// CHECK-MESSAGES-ON: :[[@LINE-1]]:63: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a05() { CObj R; auto l = [&c = R] { static CKeep s_K(c); (void)s_K; }; l(); } // C|W a static that keeps
// CHECK-MESSAGES-ON: :[[@LINE-1]]:59: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a06() { CObj R; auto l = [&c = R] { g_p = &c; }; l(); } // C|W a pointer into a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CIn R; auto l = [&c = R.m_O] { g_p = &c; }; l(); } // C|W a member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CIn R; auto l = [&c = R] { g_p = &c.m_a[1]; }; l(); } // C|W an element of a member of it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CObj R; auto &r = R; auto l = [&c = r] { g_p = &c; }; l(); } // C|W by a reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:61: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CObj R; auto *p = &R; auto l = [&c = *p] { g_p = &c; }; l(); } // C|W by a pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:63: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CObj R; auto l = [&c = R] { auto m = [&d = c] { g_p = &d; }; m(); }; l(); } // C|W two of them
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CObj R; auto l = [&c = R] { static auto s_H = fg_Hold([&d = c] { (void)d.f_Get(); }); (void)s_H; }; l(); } // C|W two, a static holder
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'R' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a13() { MO R; auto l = [&c = R] { g_p = &c[1]; }; l(); } // C|W an entry of a map
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CObj R; auto l = [&c = static_cast<CObj const &>(R)] { g_pc = &c; }; l(); } // C|W to const
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c01() { CObj R; auto l = [&, &c = R] { auto H = fg_Hold([&] { (void)c.f_Get(); }); (void)H; }; l(); } // C|C a local holder
void c02() { MP R; auto l = [&c = R] { g_p = c[1]; }; l(); } // C|C a pointer out of a map
void c03() { MP R; auto l = [c = R]() mutable { g_p = c[1]; }; l(); } // C|C out of a copy of a map
void c04() { MP R; auto l = [&c = R] { if (auto p = c.f_FindEqual(2)) g_p = *p; }; l(); } // C|C found in it
void c05() { CObj R; auto l = [&c = R] { g_p = c.m_pNext; }; l(); } // C|C what a member points to
void c06(CObj &_R) { auto l = [&c = _R] { static CObj *s_p = nullptr; s_p = nullptr; (void)c.f_Get(); }; l(); } // C|C only read
void c07() { static CObj s_R; auto l = [&c = s_R] { g_p = &c; }; l(); } // C|C a static
void c08() { CObj R; auto l = [&c = R] { CObj *p = &c; (void)p->f_Get(); }; l(); } // C|C a local pointer
