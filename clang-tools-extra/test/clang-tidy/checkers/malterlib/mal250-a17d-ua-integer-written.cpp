// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-A (the third engine audit): following a view of an annotated slot is a closed list; a view
// converted to an integer or to other bytes, stepped by a number or used in arithmetic leaves where that happens, and
// is not followed through what is made from it.
#include "malterlib-actor-phase.h"
// Mechanism 2c: an integer round trip with arithmetic, written locally.
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
struct S { DMibStaticStorage int const *m_p = nullptr; };
void d1() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; *(int const **)i = &Local; } // B control: no arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d2() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; *(int const **)(i + 0) = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d3() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; i |= 0; *(int const **)i = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d4(S &_s) { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&_s.m_p; *(int const **)(i ^ 0) = &Local; fg_Need(_s.m_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d5(DMibStaticStorage int const *_pA) { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&_pA; *(int const **)(i + 0) = &Local; fg_Need(_pA); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d6() { int Local = 0; char *pc = (char *)&g_p; *(int const **)(pc + 0) = &Local; } // B control: char pointer arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d7() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; int const **pp = (int const **)(i * 1); *pp = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
