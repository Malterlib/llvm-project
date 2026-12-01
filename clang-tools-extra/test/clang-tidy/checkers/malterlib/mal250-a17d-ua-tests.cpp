// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-A (the third engine audit): following a view of an annotated slot is a closed list; a view
// converted to an integer or to other bytes, stepped by a number or used in arithmetic leaves where that happens, and
// is not followed through what is made from it.
#include "malterlib-actor-phase.h"
// A view only compared or tested is not given anywhere: no report (the table's NONE).
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
int const *g_q = nullptr;
void d8() { int const **pp = &g_p; if (pp == nullptr) return; int const *const *q = pp; fg_Need(*q); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d9() { int const **pp = &g_p; if (pp) fg_Need(*pp); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d10() { int const **pp = &g_p; if (pp != &g_q) fg_Need(*pp); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
bool d11() { int const **pp = &g_p; return !pp; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d12() { int const **pp = &g_p; bool b = pp == &g_q; (void)b; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// A relational comparison or a difference is arithmetic: it leaves.
bool d13() { int const **pp = &g_p; return pp < &g_q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
long d14() { int const **pp = &g_p; return pp - &g_q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// A struct made from a view's bits by a bit cast: the view leaves at the bit cast.
struct SH { int const **m_pp; };
void d15() { int Local = 0; SH s{&g_p}; auto c = __builtin_bit_cast(SH, s); *c.m_pp = &Local; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void d16() { int Local = 0; auto c = __builtin_bit_cast(SH, &g_p); *c.m_pp = &Local; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// A view to void * and back: a conversion to other bytes leaves.
void d17() { int Local = 0; void *pv = &g_p; *(int const **)pv = &Local; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// A const view converted to an integer can't change the slot: no report.
void d18() { int const *const *pc = &g_p; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)pc; (void)i; } // C
