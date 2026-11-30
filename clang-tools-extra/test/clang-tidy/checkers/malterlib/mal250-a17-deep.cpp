// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U1): a store into an annotated member
// deeper than the path limit is a sink keyed by the member.
#include "malterlib-actor-phase.h"
int *g_pF;
struct S { DMibStaticStorage int *m_p = nullptr; };
struct A1 { S s; }; struct A2 { A1 a; }; struct A3 { A2 a; }; struct A4 { A3 a; }; struct A5 { A4 a; }; struct A6 { A5 a; }; struct A7 { A6 a; };
void f1(A3 &_r) { _r.a.a.s.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f2(A5 &_r) { _r.a.a.a.a.s.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f3(A7 &_r) { _r.a.a.a.a.a.a.s.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
struct CHolder { A7 m_Deep; void f() { m_Deep.a.a.a.a.a.a.s.m_p = g_pF; } };
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f5(A7 *_p) { _p->a.a.a.a.a.a.s.m_p = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
