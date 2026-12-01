// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U1): a store into an annotated member is
// a sink keyed by the member the store names, whatever the solver knows of
// the object: one reached by pointer arithmetic, a subscript, a stepped
// pointer, a reference to it.
#include "malterlib-actor-phase.h"
int g_Int;
int *g_pF;
struct S { DMibStaticStorage int *m_p = nullptr; };
void f1(S *_pS) { (_pS + 1)->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f2(S *_pS, int i) { (_pS + i)->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f3(S *_pS) { _pS[1].m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f4(S *_pS) { S *p = _pS + 1; p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f5(S *_pS) { S *p = _pS; ++p; p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f6(S *_pS, S *_pEnd) { for (S *p = _pS; p != _pEnd; ++p) p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f7(S *_pS) { (*(_pS + 1)).m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f8() { S a[3]; S *p = a + 1; p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f9(S *_pS) { int **pp = &_pS->m_p; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f10(S *_pS) { S &r = *(_pS + 1); r.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
