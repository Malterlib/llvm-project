// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// Assignment 18 item 6 (the fifth engine audit's U1): row 28 of the pass: a local written in one operand of an
// evaluation whose operands the language doesn't sequence and read in another is OPEN; sequenced, it stays EXACT.
int fg_NeedI(int const *_p);
void fg_Two(int, int);
struct CR { CR(int, int); };
inline constexpr int gc_X = 1;
void o1() { int L = 0; int const *p = &gc_X; fg_Two(fg_NeedI(p), [&] { p = &L; return 0; }()); }
// CHECK-LABEL: cells o1
// CHECK: Local(p) OPEN by 28 unsequenced operands
int o2() { int L = 0; int const *p = &gc_X; return fg_NeedI(p) + [&] { p = &L; return 0; }(); }
// CHECK-LABEL: cells o2
// CHECK: Local(p) OPEN by 28 unsequenced operands
void o3() { int L = 0; int const *p = &gc_X; CR r(fg_NeedI(p), (p = &L, 0)); (void)r; }
// CHECK-LABEL: cells o3
// CHECK: Local(p) OPEN by 28 unsequenced operands
void o3b() { int L = 0; int const *p = &gc_X; CR r{fg_NeedI(p), (p = &L, 0)}; (void)r; }
// CHECK-LABEL: cells o3b
// CHECK: Local(p) EXACT
void o5() { int L = 0; int const *p = &gc_X; p = &L; fg_NeedI(p); }
// CHECK-LABEL: cells o5
// CHECK: Local(p) EXACT
