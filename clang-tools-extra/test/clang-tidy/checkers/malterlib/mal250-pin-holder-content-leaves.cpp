// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
void f_5() { CD L; CVec C; C.f_Insert([&] { (void)L; }); (void)fg_Exchange(g_Vec, fg_Move(C)); } // W [7.5.3]
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_7() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto [f] = C; g_f = fg_Move(f); } // W [7.5.3] a binding of a copy
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_9() { CD L; CView V{&L, 1}; auto &[p, n] = V; g_p = p; } // W [7.5.3]
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_21() { CD L; CVec C; CVec D; C.f_Insert([&] { (void)L; }); fg_Swap(C, D); } // C [7.5.3] both stay
void f_22() { CD L; CVec C; fg_Swap(C, g_Vec); C.f_Insert([&] { (void)L; }); } // C [2.1.2] before the view was kept
void f_23() { CD L; CView V{&L, 1}; auto &[p, n] = V; (void)p->m_V; g_View.m_n = n; } // C [7.2.5] a number
void f_24() { CD L; CView V{&L, 1}; CView W = fg_Exchange(V, CView()); (void)W.m_p; } // C [7.5.3]
