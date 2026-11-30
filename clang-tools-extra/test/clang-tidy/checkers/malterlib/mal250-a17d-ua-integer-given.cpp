// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-A (the third engine audit): following a view of an annotated slot is a closed list; a view
// converted to an integer or to other bytes, stepped by a number or used in arithmetic leaves where that happens, and
// is not followed through what is made from it.
#include "malterlib-actor-phase.h"
// Mechanism 2b: a view as an integer, then arithmetic.
DMibStaticStorage int const *g_p = nullptr;
struct I { __INTPTR_TYPE__ m_i; };
void fg_TakeI(I _i);
void fg_TakeInt(__INTPTR_TYPE__ _i);
void fg_TakePP(int const **_pp);
// In another translation unit: void fg_TakeInt(__INTPTR_TYPE__ _i) { thread_local int t_X; *(int const **)_i = &t_X; }
void c1() { fg_TakeInt((__INTPTR_TYPE__)&g_p); } // B plain conversion
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c2() { fg_TakeInt((__INTPTR_TYPE__)&g_p + 0); } // B + 0
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c3() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; i += 0; fg_TakeInt(i); } // B += 0
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c4() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(i ^ 0); } // B ^ 0
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c5() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(i | 0); } // B | 0
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c6() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(i - 8 + 8); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c7() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; __INTPTR_TYPE__ j = i * 1; fg_TakeInt(j); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c8() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakePP((int const **)(i + 0)); } // B back to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c9() { I s{(__INTPTR_TYPE__)&g_p}; s.m_i += 0; fg_TakeI(s); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c10() { unsigned long long u = (unsigned long long)(__INTPTR_TYPE__)&g_p; fg_TakeInt((__INTPTR_TYPE__)u); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c11() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; __INTPTR_TYPE__ h = i >> 4, l = i & 15; fg_TakeInt((h << 4) | l); } // B split and rejoined
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c12() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(-(-i)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c13() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(~~i); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c14() { int const **pp = &g_p; fg_TakePP(pp + 0); } // B pointer arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c15() { char *pc = (char *)&g_p; fg_TakePP((int const **)(pc + 0)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c16() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(i + (__INTPTR_TYPE__)0); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
