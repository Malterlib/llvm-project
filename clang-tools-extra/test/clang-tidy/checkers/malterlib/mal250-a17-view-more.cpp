// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U1): views of annotated slots in
// closures, aggregates and arrays are followed to the write through them;
// stepped back and forth, or formed from an object reached by pointer
// arithmetic, they leave where they become inexact or are stored.
#include "malterlib-actor-phase.h"
int g_Int;
int *g_pF;
void fg_Use(DMibStaticStorage int *_p);
template <typename T> void fg_Run(T const &_L) { _L(); }
struct S { DMibStaticStorage int *m_p = nullptr; };
struct CBox { int **m_pp; };

void f1(DMibStaticStorage int *_pA) { int **pp = &_pA; auto L = [pp] { *pp = g_pF; }; fg_Run(L); fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:94: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f2(DMibStaticStorage int *_pA) { int **pp = &_pA; auto L = [pp] { *pp = g_pF; }; L(); fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:87: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f3(DMibStaticStorage int *_pA) { auto L = [&] { _pA = g_pF; }; fg_Run(L); }
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:60: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:76: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f4(S &_S) { int **pp = &_S.m_p; pp++; pp--; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f5(S &_S) { int **pp = &_S.m_p; CBox B{pp}; *B.m_pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f6(S &_S) { CBox B{&_S.m_p}; CBox *pB = &B; *pB->m_pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f7(S &_S) { int **arr[1] = {&_S.m_p}; int ***p3 = arr; **p3 = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f8(S &_S, int i) { int **arr[4] = {&_S.m_p, &_S.m_p, &_S.m_p, &_S.m_p}; *arr[i] = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f9(S &_S) { int **pp = &_S.m_p; int **q = pp - 1 + 1; *q = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f10(S *_pS) { int **pp = &(_pS + 0)->m_p; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f11(S *_pS) { int **pp = &_pS[0].m_p; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f12(S (&_aS)[2]) { int **pp = &_aS[1].m_p; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f13(S (&_aS)[2]) { int **pp = &_aS[0].m_p + 0; *pp = g_pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
