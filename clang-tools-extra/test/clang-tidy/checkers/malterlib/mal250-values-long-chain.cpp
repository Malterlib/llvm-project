// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// Two pointers that are assigned to each other at 32,000 places in a loop: each place leads to all others. They are gone through with a list, not with a call for each (it ran out of stack), and what reaches a place is told once for all places that the same reaches.
#include "mal250-closure-own-root.h"
#define X1 if (g_b) p = q; if (g_b) q = p;
#define X10 X1 X1 X1 X1 X1 X1 X1 X1 X1 X1
#define X100 X10 X10 X10 X10 X10 X10 X10 X10 X10 X10
#define X1000 X100 X100 X100 X100 X100 X100 X100 X100 X100 X100
#define X4000 X1000 X1000 X1000 X1000
void a01() { CD L; CD const *p = nullptr, *q = &L; while (g_b) { X4000 X4000 X4000 X4000 } auto l = [&] { g_pc = q; }; l(); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'L' ends with its scope, but a view of it {{.*}} is kept here
