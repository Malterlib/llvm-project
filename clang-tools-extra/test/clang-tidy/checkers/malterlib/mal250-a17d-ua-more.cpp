// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-A (the third engine audit): following a view of an annotated slot is a closed list; a view
// converted to an integer or to other bytes, stepped by a number or used in arithmetic leaves where that happens, and
// is not followed through what is made from it.
#include "malterlib-actor-phase.h"
// Mechanism 2f: more ways a view of an annotated slot can lose its targets.
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
void fg_TakeInt(__INTPTR_TYPE__ _i);
void fg_TakePP(int const **_pp);
void fg_Keep(void *);
void fg_Store(NMib::NFunction::TCFunction<void ()> _f);
void n1() { fg_TakeInt(__builtin_bit_cast(__INTPTR_TYPE__, &g_p)); } // B bit_cast of the view
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n2() { int const **pp = &g_p; __INTPTR_TYPE__ i; __builtin_memcpy(&i, &pp, sizeof(i)); fg_TakeInt(i); } // B memcpy into an integer
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n3() { int const **pp = &g_p; fg_Store([&] { int Local = 0; *pp = &Local; }); } // B closure that leaves captures the view's holder
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n4() { int const **pp = &g_p; int const ***ppp = &pp; fg_TakePP(*ppp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n5(bool _b) { int const **pp = &g_p; fg_TakeInt(_b ? (__INTPTR_TYPE__)pp : 0); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n6() { int Local = 0; int const **pp = __builtin_launder(&g_p); *pp = &Local; } // B launder
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:76: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void n7() { int const **pp = &g_p; fg_TakePP((int const **)__builtin_assume_aligned(pp, 8)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n8() { int Local = 0; int const **pp = (int const **)__builtin_assume_aligned(&g_p, 8); *pp = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:100: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void n9() { int Local = 0; __INTPTR_TYPE__ i = __builtin_bit_cast(__INTPTR_TYPE__, &g_p); *(int const **)i = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n10() { int Local = 0; char Buf[sizeof(void *)]; int const **pp = &g_p; __builtin_memcpy(Buf, &pp, sizeof pp); int const **q; __builtin_memcpy(&q, Buf, sizeof q); *q = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:100: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n11() { int Local = 0; struct { int const **m_pp; } s{&g_p}; auto c = __builtin_bit_cast(decltype(s), s); *c.m_pp = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void n12() { int Local = 0; __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&g_p; *(int const **)(i & ~(__INTPTR_TYPE__)0) = &Local; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
