// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in place assigns to a holder of its maker is judged by that holder: when it ends (7.5.2), and by every way its
// content leaves (7.5.3): another name, a swap, a member, the parameter of the closure it was given to. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
using FFn = NMib::NFunction::TCFunction<void ()>;
#define COPIES [[clang::annotate("malterlib-keeps-copy-of-argument")]] // (as the framework's containers: a copy is a local's own, 7.5.3 (6))
struct CVec { CVec(); CVec(COPIES CVec const &); CVec(COPIES CVec &&); CVec &operator = (COPIES CVec const &); CVec &operator = (COPIES CVec &&); ~CVec(); void f_Insert(DMibKeepsArgument FFn &&_f); FFn m_f; };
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
void f_c5() { CD L; CVec D; D.f_Insert([&] { (void)L; }); CVec E; g_Vec = (D = E); } // W the assignment gives D on, to a copy that is written (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// A call of the closure whose argument cant be told gives it any object.
// A call of the closure whose argument can't be told gives it any object.
CVec &fg_Any();
void f_w12() { CD L; CVec C; auto f = [&](CVec &r) { CVec D; D.f_Insert([&] { (void)L; }); r = D; }; f(C); f(fg_Any()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w13(CVec _C) { CD L; CVec D; D.f_Insert([&] { (void)L; }); _C = D; } // W a parameter by value ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w14() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; [](CVec &x) { g_Vec = x; }(C); } // W by a closure given the local
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_c6() { CD L; CVec C; auto f = [&](CVec *r) { CVec D; D.f_Insert([&] { (void)L; }); *r = D; }; f(&C); } // C by pointer
void f_c7() { CD L; CVec C[2]; CVec D; D.f_Insert([&] { (void)L; }); C[1] = D; } // C an element
void f_w15() { CD L; CVec C; auto f = [&](CVec *r) { CVec D; D.f_Insert([&] { (void)L; }); *r = D; g_Vec = *r; }; f(&C); } // W by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w16() { CD L; CVec C; auto f = [&](CVec *r) { CVec D; D.f_Insert([&] { (void)L; }); *r = D; }; f(&C); f(&g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// A holder that was assigned from another, given to an undeclared parameter to const: what it holds can be copied out there (R75).
struct CRegistry { CVec m_V; CRegistry(); CRegistry(CVec const &_v); void f_Set(CVec const &_x) { m_V = _x; } void f_SetPointer(CVec const *_p) { m_V = *_p; } };
inline CRegistry g_Registry;
void fg_Look(CVec const &);
void f_w17() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; g_Registry.f_Set(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w18() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; g_Registry.f_SetPointer(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w19() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; fg_Look(C); } // W no body
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w20() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; g_Registry = CRegistry(C); } // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_c8() { CD L; CVec D; D.f_Insert([&] { (void)L; }); fg_Look(D); } // W undeclared, what C holds can leave (7.5.3a, 7.5.3c): not assigned from another
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The order (7.5.3, 2.1.2) with a second holder: a use before the closure is given takes nothing out; one of the second holder counts.
void f_c9() { CD L; CVec C; CVec D; fg_Swap(D, g_Vec); D.f_Insert([&] { (void)L; }); C = D; } // C
void f_w21() { CD L; CVec C; CVec D; for (int i = 0; i < 2; ++i) { fg_Swap(C, g_Vec); D.f_Insert([&] { (void)L; }); C = D; } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// A holder that is a member or an element of a local, given to an undeclared parameter to const with the local: a way out too (R75 (a)).
struct CParams { CVec m_v; CVec m_a[2]; int m_i = 0; void f_LeaveTo(CParams &_o) const { _o = *this; } };
inline CParams g_Params;
void fg_LookParams(CParams const &);
void fg_LookInt(int const &);
void f_w22() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); fg_LookParams(P); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w23() { CD L; CParams P; P.m_a[1].f_Insert([&] { (void)L; }); fg_LookParams(P); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w24() { CD L; CParams P; CVec &r = P.m_v; r.f_Insert([&] { (void)L; }); fg_Look(P.m_v); } // W the member itself
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w25() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); P.f_LeaveTo(g_Params); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w26() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); [](CParams const &x) { g_Params = x; }(P); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w27() { CParams P; CD L; P.m_v.f_Insert([&] { (void)L; }); } // W P ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_c10() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); fg_LookInt(P.m_i); } // W known false until 7.2.1g: a number holds nothing
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void f_c11() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); P.m_v.m_f(); } // W known false until 7.2.1g: called
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void f_c12() { CD L; CParams P; P.m_v.f_Insert([&] { (void)L; }); [](CParams const &x) { x.m_v.m_f(); }(P); } // W known false until 7.2.1g: read by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// One rule: a holder that takes part in an assignment between holders, on either side and in any order with the use (R75 (a)).
void f_w28() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; fg_Look(D); } // W the source
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w29() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); fg_Look(D); C = D; } // W before the assignment
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w30() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; g_Registry.f_Set(D); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w31() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); CVec &r = D; C = D; fg_Look(r); } // W another name
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_c13() { CD L; CVec C; CVec D; D.f_Insert([&] { (void)L; }); C = D; C.m_f(); D.m_f(); } // C only called
void f_c14() { CD L; CVec C; CVec D; fg_Look(D); D.f_Insert([&] { (void)L; }); C = D; } // W undeclared: it can keep the address and use it later
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
