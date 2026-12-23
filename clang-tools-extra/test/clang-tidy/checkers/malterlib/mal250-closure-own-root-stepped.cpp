// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): a pointer stepped by a number, to one object and into an array.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
struct CD { int m_V = 0; }; inline CD const *g_pc; bool fg_B();
void a01() { CD L; CD const *p = &L; ++p; auto l = [&] { return p; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CD L; CD const *p = &L; ++p; g_pc = p; } // W direct
void a03() { CD L; CD const *p = &L; auto l = [&] { return p; }; g_pc = l(); } // W no step
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CD L[3]; CD const *p = L; ++p; auto l = [&] { return p; }; g_pc = l(); } // W an array, stepped
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CD L[3]; CD const *p = L; ++p; g_pc = p; } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CD L[3]; CD const *p = L; auto l = [&] { return p; }; g_pc = l(); } // W no step
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CD L[3]; CD const *p = L; auto l = [&] { return p++; }; g_pc = l(); } // W a step in it
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CD L[3]; CD const *p = L; auto l = [&] { ++p; return p; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CD L[3]; CD const *p = L; ++p; auto l = [p] { return p; }; g_pc = l(); } // W by copy
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CD L[3]; CD const *p = L; p += 1; auto l = [&] { g_pc = p; }; l(); } // W stored in it
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CD L[3]; CD const *p = L; for (; fg_B(); ++p) {} auto l = [&] { return p; }; g_pc = l(); } // W a search
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CD L[3]; CD const *p = L; auto l = [&] { return p + 1; }; g_pc = l(); } // W a sum
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CD L[3]; CD const *p = L; p = p + 1; auto l = [&] { return p; }; g_pc = l(); } // W assigned a sum
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CD L[3]; CD const *p = L; p = p + 1; g_pc = p; } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { CD L[3]; CD const *p = L; --p; auto l = [&]() -> CD const & { return *p; }; g_pc = &l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { CD const *q = nullptr; { CD L[3]; CD const *p = L; ++p; auto l = [&] { q = p; }; l(); } if (q) (void)q->m_V; } // W a local keeper
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'L'{{.*}}
