// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A closure in place that assigns its own copy of a pointer and gives it back, and the variable it was copied from, which isn't assigned. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; CObj *m_pNext; }; extern bool g_b; inline CObj g_R; inline CObj *g_p; void fg_Use(CObj *_p); template <typename F> decltype(auto) fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
void a01() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; return p; }; q = l(); } fg_Use(q); } // C|W its own copy handed out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a02() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { if (g_b) p = &S; return p; }; q = l(); } fg_Use(q); } // C|W on one way
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a03() { { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; return p; }; g_p = l(); } } // C|W into a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:99: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; auto k = [&] { return p; }; return k(); }; q = l(); } fg_Use(q); } // C|W read in a closure within
// CHECK-MESSAGES-ON: :[[@LINE-1]]:136: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a05() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { auto k = [&] { p = &S; }; k(); return p; }; q = l(); } fg_Use(q); } // C|W assigned in a closure within
// CHECK-MESSAGES-ON: :[[@LINE-1]]:129: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a06() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [=, &S]() mutable { p = &S; return p; }; q = l(); } fg_Use(q); } // C|W by a default
// CHECK-MESSAGES-ON: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a07() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { CObj *r = p; p = &S; return r; }; l(); q = l(); } fg_Use(q); } // C|W left there by the run before
// CHECK-MESSAGES-ON: :[[@LINE-1]]:124: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a08() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { auto k = [p, &S]() mutable { p = &S; return p; }; return k(); }; q = l(); } fg_Use(q); } // C|W the copy of a copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:150: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a09() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; auto k = [p] { return p; }; return k(); }; q = l(); } fg_Use(q); } // C|W a copy of the assigned one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:136: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a10() { CObj *q; { CObj S; CObj *p = nullptr; q = [p, &S]() mutable { p = &S; return p; }(); } fg_Use(q); } // C|W called where it is written
// CHECK-MESSAGES-ON: :[[@LINE-1]]:56: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a11() { CObj *q; { CObj S; CObj *p = nullptr; q = fg_InPl([p, &S]() mutable { p = &S; return p; }); } fg_Use(q); } // C|W by a runner
// CHECK-MESSAGES-ON: :[[@LINE-1]]:56: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a12() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S](auto _n) mutable { p = &S; return p; }; q = l(1); } fg_Use(q); } // C|W a generic one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:113: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a13(CObj *_p) { CObj *q; { CObj S; auto l = [_p, &S]() mutable { _p = &S; return _p; }; q = l(); } fg_Use(q); } // C|W a copy of a parameter
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: 'S' ends with its scope, but what refers to it is kept here in '_p', which is declared in a scope enclosing 'S{{.*}}
void a14() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { auto f = [](CObj *&_r, CObj *_s) { _r = _s; }; f(p, &S); return p; }; q = l(); } fg_Use(q); } // C|W lent to a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:155: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a15() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; return p; }; auto m = l; q = m(); } fg_Use(q); } // C|W by a copy of the closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:66: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:118: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:118: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm'{{.*}}
void a16() { CObj *q; { CObj S; CObj *p = &S; auto l = [p]() mutable { if (g_b) p = &g_R; return p; }; q = l(); } fg_Use(q); } // C|W what it was made with
// CHECK-MESSAGES-ON: :[[@LINE-1]]:108: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a17() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { return p = &S; }; q = l(); } fg_Use(q); } // C|W the assignment itself
// CHECK-MESSAGES-ON: :[[@LINE-1]]:103: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:103: warning: 'l' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'l'{{.*}}
void a18() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { p = &S; return p; }; q = l(); } fg_Use(q); } // C|W by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:97: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a19() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p = p, &S]() mutable { p = &S; return p; }; q = l(); } fg_Use(q); } // C|W an init capture
// CHECK-MESSAGES-ON: :[[@LINE-1]]:110: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void a20() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&] { p = &S; }; l(); q = p; } fg_Use(q); } // C|W the variable, by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:87: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void c01() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; }; l(); q = p; } fg_Use(q); } // C|C the variable outside, not assigned
void c02() { CObj *q; { CObj S; CObj *p = &g_R; auto l = [p, &S]() mutable { p = &S; (void)p->f_Get(); }; l(); auto k = [&] { return p; }; q = k(); } fg_Use(q); } // C|C the variable, by another closure
void c03() { CObj *q; { CObj S; CObj *p = &g_R; auto l = [p, &S]() mutable { p = &S; (void)p->f_Get(); }; l(); auto k = [p] { return p; }; q = k(); } fg_Use(q); } // C|C another closure's copy
void c04() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p]() mutable { p = &g_R; return p; }; q = l(); } fg_Use(q); } // C|C its copy at a global
void c05() { CObj S; { CObj *p = nullptr; auto l = [p, &S]() mutable { p = &S; return p; }; CObj *q = l(); fg_Use(q); } } // C|C given to a local that ends first
void c06() { CObj *q; { CObj S; CObj *p = &g_R; auto l = [p] { return p; }; q = l(); (void)S; } fg_Use(q); } // C|C not assigned
void c07() { CObj *q; { CObj S; CObj *p = &g_R; auto l = [p, &S]() mutable { auto k = [p, &S]() mutable { p = &S; }; k(); return p; }; q = l(); } fg_Use(q); } // C|C the copy of the copy is assigned
void c08() { CObj *q; { CObj S; CObj *p = &g_R; auto l = [p, &S]() mutable { p = &S; return p->f_Get(); }; (void)l(); q = p; } fg_Use(q); } // C|C a number comes back
