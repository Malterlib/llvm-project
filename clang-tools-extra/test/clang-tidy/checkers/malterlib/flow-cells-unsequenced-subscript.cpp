// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The arguments of a subscript with several are in no order among themselves, as a call's (C++23, [expr.sub]); the object is before them.
int fg_NeedI(int const *_p);
struct CSub { int operator [] (int, int); int operator [] (int); };
struct CStatic { static int operator [] (int, int); };
struct CPack { template <typename ...T> int operator [] (T...); };
CSub &fg_Sub(int);
inline constexpr int gc_X = 1;
void s1(CSub _s) { int L = 0; int const *p = &gc_X; _s[fg_NeedI(p), [&] { p = &L; return 0; }()]; }
// CHECK-LABEL: cells s1
// CHECK: Local(p) OPEN by 28 unsequenced operands
void s2(CSub _s) { int L = 0; int const *p = &gc_X; _s[fg_NeedI(p), (p = &L, 0)]; }
// CHECK-LABEL: cells s2
// CHECK: Local(p) OPEN by 28 unsequenced operands
void s3(CStatic _s) { int L = 0; int const *p = &gc_X; _s[(p = &L, 0), fg_NeedI(p)]; }
// CHECK-LABEL: cells s3
// CHECK: Local(p) OPEN by 28 unsequenced operands
void s4(CPack _s) { int L = 0; int const *p = &gc_X; _s[fg_NeedI(p), 1, (p = &L, 0)]; }
// CHECK-LABEL: cells s4
// CHECK: Local(p) OPEN by 28 unsequenced operands
void s5() { int L = 0; int const *p = &gc_X; fg_Sub(fg_NeedI(p))[(p = &L, 0)]; }
// CHECK-LABEL: cells s5
// CHECK: Local(p) EXACT
void s6() { int L = 0; int const *p = &gc_X; fg_Sub(fg_NeedI(p))[(p = &L, 0), 1]; }
// CHECK-LABEL: cells s6
// CHECK: Local(p) EXACT
void s7(CSub _s) { int L = 0; int const *p = &gc_X; _s[(p = &L, fg_NeedI(p)), 1]; }
// CHECK-LABEL: cells s7
// CHECK: Local(p) EXACT
