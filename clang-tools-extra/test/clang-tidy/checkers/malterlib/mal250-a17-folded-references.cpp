// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U5): a folded reference to memory (a
// global, a static member, a static local) reads what that memory holds, as
// its declaration says, never the address of it.
#include "malterlib-actor-phase.h"
void fg_Take(DMibStaticStorage int const *_p);
int const *g_p;
void f1() { int Local = 0; static int const *s_p = &Local; int const *const &r = s_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f2() { int const *const &r = g_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f3() { int const *const &r = g_p; int const *q = r; fg_Take(q); }
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f4() { int const *&r = g_p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f5(int const *_p) { int const *const &r = _p; fg_Take(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct S { int const *m_p; void f() { int const *const &r = m_p; fg_Take(r); } };
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
