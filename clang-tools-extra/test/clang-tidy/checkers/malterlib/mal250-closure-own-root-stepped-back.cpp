// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): a pointer stepped off a single object.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
struct CD { int m_V = 0; }; inline CD const *g_pc; bool fg_B();
void a01() { CD L; CD const *p = &L; ++p; --p; auto l = [&] { return p; }; g_pc = l(); } // W it is L again
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CD L; CD const *p = &L; ++p; auto l = [&] { return p - 1; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CD L; CD const *p = &L; ++p; --p; g_pc = p; } // W direct
void a04() { CD L; CD const *p = &L; p += 1; p -= 1; auto l = [p] { return p; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CD L; CD const *p = &L; p += 0; auto l = [&] { return p; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CD L; CD const *p = &L; p++; auto l = [&]() -> CD const & { return p[-1]; }; g_pc = &l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { struct CS { CD m_a, m_b; } L; CD const *p = &L.m_a; ++p; auto l = [&] { return p; }; g_pc = l(); } // W a part of L
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { int L = 0; int const *p = &L; ++p; auto l = [&] { return p - 1; }; static int const *s_p; s_p = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CD L; CD const *b = &L, *e = &L + 1; for (; b != e; ++b) {} auto l = [&] { return b - 1; }; g_pc = l(); } // W a loop over one
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
