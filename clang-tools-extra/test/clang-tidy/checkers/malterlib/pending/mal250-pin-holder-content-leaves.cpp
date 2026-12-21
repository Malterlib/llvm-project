// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A local that keeps a view of another local leaves with what it holds where its CONTENT leaves: by a swap, an exchange, a
// binding. A silent miss without it: the holder itself is never named again. A swap with a holder that stays local, and one
// made before the view was kept, keep nothing outside.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; };
using FFn = NMib::NFunction::TCFunction<void ()>;
struct CVec { CVec(); CVec(CVec const &); CVec(CVec &&); CVec &operator = (CVec const &); CVec &operator = (CVec &&); ~CVec(); void f_Insert(DMibKeepsArgument FFn &&_f); FFn m_f; };
struct CView { CD const *m_p = nullptr; int m_n = 0; };
inline FFn g_f;
inline CVec g_Vec;
inline CView g_View;
inline CD const *g_p = nullptr;
template <typename tf_CType> void fg_Swap(tf_CType &_Left, tf_CType &_Right);
void f_1() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Swap(C, g_Vec); } // W [7.5.3] swapped into a global
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_2() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Swap(g_Vec, C); } // W [7.5.3] the other operand
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_3() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Swap(C.m_f, g_f); } // W [7.5.3] a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_4() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_Vec = fg_Exchange(C, CVec()); } // W [7.5.3] an exchange gives what it held
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_6() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto &[f] = C; g_f = f; } // W [7.5.3] a binding of it
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_8() { CD L; CView V; V.m_p = &L; fg_Swap(V, g_View); } // W [7.5.3] a plain view
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_10() { CD L; CView V{&L, 1}; g_View = fg_Exchange(V, CView()); } // W [7.5.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_11() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto f = [&] { fg_Swap(C, g_Vec); }; f(); } // W [7.5.3] in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_12(CVec &o_Vec) { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Swap(C, o_Vec); } // W [7.5.3] into a parameter's referent
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
