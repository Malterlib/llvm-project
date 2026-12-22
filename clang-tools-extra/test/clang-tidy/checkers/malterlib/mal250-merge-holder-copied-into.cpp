// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in place assigns to a holder of its maker is judged by that holder: when it ends (7.5.2), and by every way its
// content leaves (7.5.3): another name, a swap, a member, the parameter of the closure it was given to. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
using FFn = NMib::NFunction::TCFunction<void ()>;
struct CVec { CVec(); CVec(CVec const &); CVec(CVec &&); CVec &operator = (CVec const &); CVec &operator = (CVec &&); ~CVec(); void f_Insert(DMibKeepsArgument FFn &&_f); FFn m_f; };
inline CVec g_Vec;
inline FFn g_f;
void fg_Swap(CVec &, CVec &);
void f_c1() { CD L; CVec C; auto f = [&](CVec &r) { CVec D; D.f_Insert([&] { (void)L; }); r = D; }; f(C); } // C C ends first
void f_c2() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; } // C
void f_w1() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; CVec &r = C; g_Vec = r; } // W another name
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w2() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; fg_Swap(C, g_Vec); } // W a swap
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w3() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; g_f = C.m_f; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w4() { CD L; CVec C; auto f = [&](CVec &r) { CVec D; D.f_Insert([&] { (void)L; }); r = D; g_Vec = r; }; f(C); } // W by the parameter's name
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w5() { CD L; CVec C; auto f = [&](CVec &r) { CVec D; D.f_Insert([&] { (void)L; }); r = D; }; f(C); g_Vec = C; } // W by the local's name after
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w6() { CD L; CVec C; auto f = [&](CVec &r) { CVec D; D.f_Insert([&] { (void)L; }); r = D; }; f(C); f(g_Vec); } // W one of the calls gives a global
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w7() { CVec C; CD L; CVec D; D.f_Insert([&] { (void)L; }); C = D; } // W C ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The result of an assignment is the object assigned to.
void f_w8() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); g_Vec = (C = D); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w9() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); g_f = (C = D).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CVec f_w10() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); return C = D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w11() { CD L; CVec A; CVec C; CVec D; D.f_Insert([&] { (void)L; }); A = C = D; g_Vec = A; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_c3() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); CVec &r = C = D; r.m_f(); } // C
void f_c4() { CD L; CVec A; CVec C; CVec D; D.f_Insert([&] { (void)L; }); A = C = D; } // C
void f_c5() { CD L; CVec D; D.f_Insert([&] { (void)L; }); CVec E; g_Vec = (D = E); } // C what D held is replaced
