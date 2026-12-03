// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0, after the second audit (N3): co_return is a way out
// like return: a non-const view of an annotated slot given by it leaves.
#include "malterlib-actor-phase.h"
// Mechanism 2, part e: a view of an annotated slot given by co_return.
TCFuture<int> fg_Wait();
struct S { DMibStaticStorage int const *m_p = nullptr; };
DMibStaticStorage int const *g_p = nullptr;
TCFuture<int const **> x1(S &_s) { co_await fg_Wait(); co_return &_s.m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int const **> x2(S &_s) { int const **pp = &_s.m_p; co_await fg_Wait(); co_return pp; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int const **> x3() { co_return &g_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<void *> x4() { co_return (void *)&g_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int const **> x5(S *_p) { co_return &_p->m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
auto x6 = []() -> TCFuture<int const **> { co_return &g_p; }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
int const **x7() { return &g_p; } // B (control: plain return)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
