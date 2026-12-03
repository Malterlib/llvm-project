// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U5): folded references to annotated and
// plain globals, static members, static locals, thread-locals and array
// elements, read or stepped.
#include "malterlib-actor-phase.h"
void fg_Take(DMibStaticStorage int const *_p);
int const *g_p;
DMibStaticStorage int const *g_pS = nullptr;
struct CS { static int const *ms_p; };
int const *fg_Plain();
void f1() { int L = 0; auto &r = g_pS; r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_pS' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'g_pS' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
void f2() { fg_Take(CS::ms_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f3() { auto const &r = CS::ms_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f4() { static int const *s_p = fg_Plain(); auto &r = s_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f5() { int const *const &r = g_p; fg_Take(r + 0); }
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f6() { auto &r = g_p; int const *q = r; fg_Take(q); }
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f7() { int const *x = fg_Plain(); auto &r = x; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
thread_local int const *t_p;
void f8() { auto &r = t_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
int t_Arr[2];
int const *g_aP[2];
void f9() { auto &r = g_aP[1]; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
