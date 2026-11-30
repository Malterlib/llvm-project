// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U2): a store into an annotated member of
// an object the solver can't name (a call's result, memory, a cast from an
// integer) is a sink keyed by the member.
#include "malterlib-actor-phase.h"
int *g_pF;
struct S { DMibStaticStorage int *m_p = nullptr; };
S *fg_Get();
S &fg_GetRef();
S *g_pS;
struct C { S *m_pS; S m_a[4]; void f(int i) { m_pS->m_p = g_pF; m_a[i].m_p = g_pF; } };
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f1() { fg_Get()->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f2() { fg_GetRef().m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f3() { S *p = fg_Get(); p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f4() { g_pS->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f5(S **_pp) { (*_pp)->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f6(int x) { S *p = reinterpret_cast<S *>(x); p->m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
