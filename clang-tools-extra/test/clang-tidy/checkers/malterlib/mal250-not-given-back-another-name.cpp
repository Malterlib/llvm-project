// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibNotGivenBack: what leaves by another name of the parameter leaves (at the default options). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
struct CPl { int m_a; }; struct CPlH { CPl *m_p; CPlH(); CPlH(CPlH const &); }; struct CFo { CFo(); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; }; struct CKey { CPl m_Plain; CPl *m_pPtr; CFo m_f; CPlH f_GetH(); CPlH &f_GetHR(); CFo f_GetF(); void f_Run(); }; inline CPlH *g_pH; inline CFo *g_pF; struct CHM { CPlH m_H; };
int t1(DMibNotGivenBack CKey &_k) { CKey &r = _k; g_pH = new CPlH(r.f_GetH()); return 0; } // W the heap
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 't1' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t2(DMibNotGivenBack CKey &_k) { CKey &r = _k; static CPlH s(r.f_GetH()); return 0; } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 't2' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t3(DMibNotGivenBack CKey &_k) { CKey &r = _k; g_pF = new CFo(r.f_GetF()); return 0; } // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 't3' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t4(DMibNotGivenBack CKey &_k) { CKey &r = _k; g_pH = new CPlH(r.f_GetHR()); return 0; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 't4' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t5(DMibNotGivenBack CKey &_k) { CKey &r = _k; throw CPlH(r.f_GetH()); } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 't5' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t6(DMibNotGivenBack CKey &_k) { CKey &r = _k; CKey &s = r; g_pH = new CPlH(s.f_GetH()); return 0; } // W two names
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 't6' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t7(DMibNotGivenBack CKey *_p) { g_pH = new CPlH(_p->f_GetH()); return 0; } // W a pointer parameter
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 't7' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t8(DMibNotGivenBack CKey *_p) { CKey &r = *_p; g_pH = new CPlH(r.f_GetH()); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 't8' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int t9(DMibNotGivenBack CKey &_k) { [&] { g_pH = new CPlH(_k.f_GetH()); }(); return 0; } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 't9' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of i{{.*}}
int c1(DMibNotGivenBack CKey &_k) { CKey &r = _k; CPlH h(r.f_GetH()); r.f_Run(); return h.m_p->m_a; } // C
