// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A swap keeps what a local holder holds local only with another object that can hold it and stays (R88). W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo &operator = (CFo const &); ~CFo(); void *m_p; };
struct CVec; struct CReg { bool operator == (CVec const &_v); void f_Swap(CVec &_v); void swap(CVec &_v); }; struct CVec { CFo m_f; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Attach(CVec &_o); CVec &operator << (CFo const &_f); };
inline CVec g_Vec; inline CReg g_Reg; void swap(CVec &_a, CVec &_b, CVec &_c); void fg_Swap(CVec &_a, int _n); void fg_SwapAll(CVec &_a, CVec &_b); struct CA { CVec m_a[2]; };
#define INS C.f_Insert([&] { (void)L; })
void a1() { CD L; CVec C; CVec D; INS; swap(C, D, g_Vec); } // W a third one outside
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a2() { CD L; CVec C; INS; fg_Swap(C, 1); } // W nothing it is swapped with is told
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a3() { CD L; CVec C; INS; g_Reg.f_Swap(C); } // W swapped into a global's member function
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a4() { CD L; CVec C; INS; g_Vec.f_Attach(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a5() { CD L; CVec C; INS; C.f_Attach(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a6() { CD L; CA C; C.m_a[0].f_Insert([&] { (void)L; }); swap(C.m_a[0], g_Vec, C.m_a[1]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a7() { CD L; CVec C; INS; g_Vec << C.m_f; } // W an insertion operator to const
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a8() { CD L; CVec C; INS; fg_SwapAll(C, g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
