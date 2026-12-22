// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local that holds a closure, given by its address. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace NF { template <typename t_C> struct TCFunction; template <typename t_R, typename ...tp_P> struct TCFunction<t_R (tp_P...)> { TCFunction(); ~TCFunction(); TCFunction(TCFunction const &); TCFunction(TCFunction &&); TCFunction &operator = (TCFunction const &); TCFunction &operator = (TCFunction &&); template <typename F> TCFunction(DMibKeepsArgument F &&_f) { mp_p = new auto(_f); } t_R operator () (tp_P...) const; void *mp_p = nullptr; }; }
using FF = NF::TCFunction<void ()>; struct CP { FF m_f; int m_n = 0; }; inline CP g_P; inline FF g_f; inline FF const *g_pf; inline int g_i;
CP cpP(FF const *_p); CP cp(FF const &_f); FF const *pp(FF const *_p); int np(FF const *_p); void tp(FF const *_p); void tr(FF const &_f); FF fp(FF const *_p); void tcp(FF *_p);
#define X(N, S) void N() { int L = 0; FF f = [&] { ++L; }; S; }
X(a01, g_P = cpP(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a02, g_f = cpP(&f).m_f) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a03, g_P = cp(f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a04, g_f = fp(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a05, g_pf = pp(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a06, g_i = np(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a07, tp(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a08, tr(f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a09, tcp(&f)) // C|W known (right: W|W) changeable
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a10, FF const *q = &f; tp(q)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a11, tp((&f))) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a12, g_pf = &f) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:15: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:15: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
X(a13, g_f = *&f) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
X(a14, (void)cpP(&f)) // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
#define Y(N, S) void N() { int L = 0; auto l = [&] { ++L; }; S; }
template <typename T> void ct(T const *_p) { (void)_p; } template <typename T> T const *cg(DMibReturnsPart() T const *_p) { return _p; } template <typename T> int cn(T const *_p) { return _p != nullptr; } inline void const *g_pv;
Y(b01, ct(&l)) // C|W a closure itself, by its address: it can be copied out (R168 (a))
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
Y(b02, g_pv = cg(&l)) // C|W what the call gives is it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:15: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
Y(b03, g_i = cn(&l)) // C|W the same
// CHECK-MESSAGES-ON: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
