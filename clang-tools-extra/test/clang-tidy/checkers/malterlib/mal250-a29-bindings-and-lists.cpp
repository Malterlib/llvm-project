// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29: the old engine's const condition walks the parents a node has in the body it judges: a structured
// binding's use names the member its binding designates, and a braced list's elements have the parents of its
// semantic form (the conversion to const there exempts the view). Both engines report the same lines.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };
CS g_S;
TV fg_Id(TV);
void fg_TakeConst(TV const *);
void f1() { auto &[p, q] = g_S; TV *pp = &p; *pp = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void f2() { auto &[p, q] = g_S; fg_TakeConst(&p); }
void f3() { auto &[p, q] = g_S; TV l = p; (void)l; }
void f4() { auto &[p, q] = g_S; p = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:37: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:37: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
void f5() { auto &[p, q] = g_S; TV &r = p; r = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void f6() { auto const &[p, q] = g_S; TV const *pc = &p; (void)pc; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_TakeConstRef(TV const &);
void f7() { TV const *a[1] = {&g_S.m_p}; (void)a; }
void f8() { fg_TakeConstRef({g_S.m_p}); }
struct SH { TV const *m_pc; };
void f9() { SH h{&g_S.m_p}; (void)h; }
void f10() { TV *a[1] = {&g_S.m_p}; *a[0] = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
