// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-A (the third engine audit): following a view of an annotated slot is a closed list; a view
// converted to an integer or to other bytes, stepped by a number or used in arithmetic leaves where that happens, and
// is not followed through what is made from it.
#include "malterlib-actor-phase.h"
// Mechanism 2d: integer conversions and selections of a view made integer.
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
void fg_TakeInt(__INTPTR_TYPE__ _i);
void fg_TakeU(__UINTPTR_TYPE__ _i);
void fg_TakePP(int const **_pp);
void e1() { __UINTPTR_TYPE__ u = (__UINTPTR_TYPE__)&g_p; fg_TakeU(u); } // B control: uintptr directly
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e2() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeU((__UINTPTR_TYPE__)i); } // B integral conversion
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e3() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; long long l = i; fg_TakeInt(l); } // B implicit integral conversion
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e4(bool _b) { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakeInt(_b ? i : 0); } // B conditional
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e5() { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; fg_TakePP((int const **)(char *)i); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e6() { int const **pp = (int const **)((char *)nullptr + (__INTPTR_TYPE__)&g_p); fg_TakePP(pp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e7() { int Local = 0; unsigned long long u = (unsigned long long)&g_p; *(int const **)u = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e8() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; __INTPTR_TYPE__ j = i; *(int const **)j = &Local; } // B copy
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:113: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e9() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; *(int const **)(__INTPTR_TYPE__)(__UINTPTR_TYPE__)i = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
