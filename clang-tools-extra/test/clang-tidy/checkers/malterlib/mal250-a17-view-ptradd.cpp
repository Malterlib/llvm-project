// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U1): a non-const view of an annotated
// slot is followed while it shows the slot as a place; where pointer
// arithmetic makes it inexact (`pp + 0`, `pp[0]`, `pp += 0`, through an
// integer or a `char *`), that is a leaving, reported Unfollowed there, or the
// write through it is reported.
#include "malterlib-actor-phase.h"
typedef unsigned long uintptr_t;
int g_Int;
int *g_pKeep;
void fg_Use(DMibStaticStorage int *_p);
void fg_Later();

void f1(DMibStaticStorage int *_pA, int *_pF) { int **pp = &_pA; *(pp + 0) = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f2(DMibStaticStorage int *_pA, int *_pF) { int **pp = &_pA; pp[0] = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f3(DMibStaticStorage int *_pA, int *_pF) { int **pp = &_pA; pp += 0; *pp = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f4(DMibStaticStorage int *_pA, int *_pF) { int **pp = &_pA + 1; pp[-1] = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f5(DMibStaticStorage int *_pA, int *_pF) { uintptr_t u = (uintptr_t)&_pA; *(int **)u = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f6(DMibStaticStorage int *_pA, int *_pF) { (&_pA)[0] = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f7(DMibStaticStorage int *_pA, int *_pF) { *(&_pA + 0) = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f8(DMibStaticStorage int *_pA, int *_pF) { char *pc = (char *)&_pA; *(int **)(pc + 0) = _pF; fg_Use(_pA); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// local static annotated variable
void f9(int *_pF) { DMibStaticStorage int *pL = &g_Int; int **pp = &pL; *(pp + 0) = _pF; fg_Use(pL); }
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'pL' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// member
struct C { DMibStaticStorage int *m_p = nullptr; void f(int *_pF) { int **pp = &m_p; *(pp + 0) = _pF; } };
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// ptradd into the address taken from a local array of slots
void f11(int *_pF) { DMibStaticStorage int *aL[2] = {&g_Int, &g_Int}; int **pp = aL; *(pp + 1) = _pF; fg_Use(aL[1]); }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'aL' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only for a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
