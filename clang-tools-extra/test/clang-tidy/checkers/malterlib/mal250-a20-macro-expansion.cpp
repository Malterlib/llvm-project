// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 20 item 3 (CONTRACTS.md §2.5.0, after the seventh audit): a report about code written in a macro's body is
// placed at the expansion in the function, as the old engine places it: one report per use, which a NOLINT at the use
// reaches (the new engine reported at the macro's definition).
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
DMibStaticStorage TV g_p2 = &gc_C;
inline TV *g_pView;
bool fg_B();
void fg_Need(DMibStaticStorage TV _p);
#define MID(x) (x)
#define MSTORE(v, x) ((v) = (x))
#define MVIEW (&g_p)
#define MNEED(x) fg_Need(x)
void m02() { g_pView = MID(&g_p); } // B a view of the slot through a macro: reported at the use
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m03() { char L = 0; (fg_B() ? g_p : g_p2) = MID(&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'g_p2' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
void m04() { TV *v = nullptr; MSTORE(v, &g_p); char L = 0; *v = &L; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m07() { char L = 0; fg_Need(MID(&L)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void m08() { g_pView = MVIEW; } // B the macro's body is the view
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m09() { char L = 0; MNEED(&L); } // B the call is the macro's body
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void m10() { g_pView = MVIEW; g_pView = MVIEW; } // B each use reported
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c01() { fg_Need(MID(&gc_C)); } // C
