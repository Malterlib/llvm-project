// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U2): the member stores of heap objects,
// parameters, conditionals, casts and closures, each a sink keyed by the
// member it names.
#include "malterlib-actor-phase.h"
int *g_pF;
int g_Int;
struct S { DMibStaticStorage int *m_p = nullptr; };
S *fg_Get();
void f1() { S *p = new S{g_pF}; (void)p; }
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f2() { S *p = new S; p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f3() { S s{g_pF}; (void)s; }
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f4(S *_p, bool b) { S Local; S *p = b ? _p : &Local; p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f5(S *_p) { _p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f6(S &_r) { _r.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f7() { S &r = *fg_Get(); r.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
template <typename T> void f8(T *_p) { _p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
template void f8<S>(S *);
void f9(void *_pv) { static_cast<S *>(_pv)->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f10(S *_p) { auto L = [_p] { _p->m_p = g_pF; }; L(); }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f11(S *_p) { auto L = [_p] { _p->m_p = g_pF; }; auto L2 = L; L2(); }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
