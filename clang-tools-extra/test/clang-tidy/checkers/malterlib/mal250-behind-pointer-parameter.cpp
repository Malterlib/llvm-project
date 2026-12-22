// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// What a pointer parameter points to doesn't end with the parameter, also in a closure. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CGr { CGr *m_pRaw = nullptr; int m_n = 0; }; struct CWk { CGr m_a[4]; CGr *m_pG; CGr &f_Get(int _i); }; inline CGr *g_p; inline CWk **g_pp; inline void *g_pv; inline CWk *g_pW; struct CVw { CGr const *m_p; }; inline CVw g_Vw;
void a01(CWk *_p) { auto f = [&] { _p->m_a[1].m_pRaw = &_p->m_a[0]; }; f(); } // C|C inside what it points to
void a02(CWk *_p) { auto f = [&] { g_p = &_p->m_a[0]; }; f(); } // C|C into a global
void a03(CWk *_p) { auto f = [&] { g_pW = _p; }; f(); } // C|C the pointer's value
void a04(CWk *_p) { CWk *q = _p; auto f = [&] { g_p = &q->m_a[0]; }; f(); } // C|C by a local pointer
void a05(CWk *_p) { auto &W = *_p; auto f = [&] { g_p = &W.m_a[0]; }; f(); } // C|C by a reference
void a06(CWk *_p) { auto f = [=] { g_p = &_p->m_a[0]; }; f(); } // C|C by copy
void a07(CWk *_p) { auto f = [&] { auto g = [&] { g_p = &_p->m_a[0]; }; g(); }; f(); } // C|C two deep
void a08(CWk *_p) { auto f = [&] { g_Vw = CVw{&_p->m_a[0]}; }; f(); } // C|C in a view
void a09(CWk *_p) { auto f = [&](CWk *_q) { g_p = &_q->m_a[0]; }; f(_p); } // C|C handed on
void a10(CWk &_r) { auto f = [&] { g_p = &_r.m_a[0]; }; f(); } // C|C a reference
void a11(CWk *_p) { auto f = [&] { g_p = &_p->f_Get(1); }; f(); } // C|C an accessor
void w01(CWk *_p) { auto f = [&] { g_pp = &_p; }; f(); } // C|W the parameter's own address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w02(CWk *_p) { auto f = [&] { g_pv = &_p; }; f(); } // C|W as void
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w03(CWk *_p) { CWk **q = &_p; auto f = [&] { g_pp = q; }; f(); } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w04() { CWk L; auto f = [&] { g_p = &L.m_a[0]; }; f(); } // C|W a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w05() { CWk L; CWk *q = &L; auto f = [&] { g_p = &q->m_a[0]; }; f(); } // C|W by a pointer to a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w06() { CWk L; auto f = [&](CWk *_q) { g_p = &_q->m_a[0]; }; f(&L); } // C|W handed on
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w07(CWk *_p) { CWk L; _p = &L; auto f = [&] { g_p = &_p->m_a[0]; }; f(); } // C|W the parameter pointed at a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what refers to it is kept here in '_p', which is declared in a scope enclosing 'L{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w08(CWk _w) { auto f = [&] { g_p = &_w.m_a[0]; }; f(); } // C|W a parameter by value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: '_w' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w09() { CWk L; auto f = [&](CWk *_q) { auto g = [&] { g_p = &_q->m_a[0]; }; g(); }; f(&L); } // C|W two deep
// CHECK-MESSAGES-ON: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w10(CWk *_p) { auto f = [&] { CWk I; _p->m_a[1].m_pRaw = &I.m_a[0]; }; f(); } // C|W the closure's own local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:63: warning: 'I' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w11(CWk const *_p) { auto f = [&] { static CWk const *s; s = _p; }; f(); } // C|W a pointer to const, kept
// CHECK-MESSAGES-ON: :[[@LINE-1]]:67: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
