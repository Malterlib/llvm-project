// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A pointer that a closure in place changes otherwise than by its name, its own copy or by reference, and gives back. The lines marked known are answered where a closure is read where it runs. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; CObj *m_pNext; }; struct CBox { CObj *m_p = nullptr; void f_Set(DMibKeepsArgument CObj *_p) { m_p = _p; } }; extern bool g_b; inline CObj g_R; inline CObj *g_p; void fg_Use(CObj *_p); void fg_Put(CObj *&_r, CObj *_p); void fg_PutP(CObj **_r, CObj *_p);
void b01() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { auto &r = p; r = &S; return p; }; q = l(); } fg_Use(q); } // C|W by a reference to the copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:119: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b02() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { CObj **r = &p; *r = &S; return p; }; q = l(); } fg_Use(q); } // C|W by a pointer to it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:122: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b03() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { fg_Put(p, &S); return p; }; q = l(); } fg_Use(q); } // C|W by a function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:113: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b04() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { fg_PutP(&p, &S); return p; }; q = l(); } fg_Use(q); } // C|W by a function, a pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b05() { CObj *q; { CObj S; CBox p; auto l = [p, &S]() mutable { p.m_p = &S; return p.m_p; }; q = l(); } fg_Use(q); } // C|W a member of a copied object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:103: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b06() { CObj *q; { CObj S; CBox p; auto l = [p, &S]() mutable { p.f_Set(&S); return p.m_p; }; q = l(); } fg_Use(q); } // C|W by its function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:104: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b07() { CObj *q; { CObj S; CObj *p[2] = {}; auto l = [p, &S]() mutable { p[1] = &S; return p[1]; }; q = l(); } fg_Use(q); } // C|W an element of a copied array
// CHECK-MESSAGES-ON: :[[@LINE-1]]:110: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b08() { CObj *q; { CObj S; CObj *p = nullptr; CObj *t = &S; auto l = [p, t]() mutable { p = t; return p; }; q = l(); } fg_Use(q); } // C|W from another copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b09() { CObj *q; { CObj S[2]; CObj *p = S; auto l = [p]() mutable { ++p; return p; }; q = l(); } fg_Use(q); } // C|W stepped
// CHECK-MESSAGES-ON: :[[@LINE-1]]:96: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void b10() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [p, &S]() mutable { (g_b ? p : p) = &S; return p; }; q = l(); } fg_Use(q); } // C|W a conditional place
// CHECK-MESSAGES-ON: :[[@LINE-1]]:118: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d01() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { auto &r = p; r = &S; return p; }; q = l(); } fg_Use(q); } // C|W b01 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:110: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d02() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { CObj **r = &p; *r = &S; return p; }; q = l(); } fg_Use(q); } // C|W b02 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:113: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d03() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { fg_Put(p, &S); return p; }; q = l(); } fg_Use(q); } // C|W b03 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:104: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:104: warning: 'p' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'p'{{.*}}
void d04() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { fg_PutP(&p, &S); return p; }; q = l(); } fg_Use(q); } // C|W b04 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:106: warning: 'p' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'p'{{.*}}
void d05() { CObj *q; { CObj S; CBox p; auto l = [&p, &S] { p.m_p = &S; return p.m_p; }; q = l(); } fg_Use(q); } // C|W b05 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:94: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d06() { CObj *q; { CObj S; CBox p; auto l = [&p, &S] { p.f_Set(&S); return p.m_p; }; q = l(); } fg_Use(q); } // C|W b06 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:95: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d07() { CObj *q; { CObj S; CObj *p[2] = {}; auto l = [&p, &S] { p[1] = &S; return p[1]; }; q = l(); } fg_Use(q); } // C|W b07 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:101: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
void d10() { CObj *q; { CObj S; CObj *p = nullptr; auto l = [&p, &S] { (g_b ? p : p) = &S; return p; }; q = l(); } fg_Use(q); } // C|W b10 by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:109: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
