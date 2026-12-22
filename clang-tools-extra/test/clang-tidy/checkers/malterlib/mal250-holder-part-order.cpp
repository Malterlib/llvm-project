// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure kept in a member of a local ends with that local (7.5.2): what its captures designate, by any name, ends after it.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; }; using FFn = NMib::NFunction::TCFunction<void ()>; CD *fg_Some(); inline CD g_D; inline bool g_b;
struct CKeeper { CKeeper(DMibKeepsArgument CD const &_d) : m_p(&_d) {} CD const *m_p; };
struct CVec { FFn m_f; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); template <typename F> void f_Insert(DMibKeepsArgument F &&_f) {} void f_Run(); };
struct CP { CVec m_v; CVec m_a[2]; int m_n = 0; };
struct CPlain { int m_a = 0; CD m_d; };
void fg_C(CP const &); void fg_N(int const &);
void p01() { CD L; CP P; P.m_v.f_Insert([&] { (void)L; }); fg_C(P); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p02() { CD L; CP P; P.m_v.f_Insert([&] { (void)L; }); fg_N(P.m_n); } // W known false until 7.2.1g: a number of it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p03() { CP P; CD L; P.m_v.f_Insert([&] { (void)L; }); } // W ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p04() { CP P; CD L; P.m_v.f_Insert([p = &L] { (void)p; }); } // W by an init capture of its address
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p05() { CP P; CD L; P.m_v.f_Insert([&r = L] { (void)r; }); } // W by an init capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p06() { CP P; CD L; CD &r = L; P.m_v.f_Insert([&r] { (void)r; }); } // W by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p07() { CP P; CD L; CD *p = &L; P.m_v.f_Insert([p] { (void)p; }); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p08() { CP P; CD L; auto l = [&] { (void)L; }; P.m_v.f_Insert(l); } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p09() { CP P; { CD L; P.m_v.f_Insert([&] { (void)L; }); } } // W an outer scope
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here in 'P', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p10() { CP P; CD L; P.m_a[1].f_Insert([&] { (void)L; }); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p11(CP _P) { CD L; _P.m_v.f_Insert([&] { (void)L; }); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what refers to it is kept here in '_P', which is declared in a scope enclosing 'L''s and can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p12() { CP P; CD L; P.m_v.f_Insert([L] { (void)L; }); } // C a copy
void p13() { CD L; CP P; P.m_v.f_Insert([&] { (void)L; }); P.m_v.f_Run(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p14() { CP P; static CD S; P.m_v.f_Insert([&] { (void)S; }); } // C
void p15() { CP P; CD L; auto l = [&] { P.m_v.f_Insert([&] { (void)L; }); }; l(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p16() { CP P; CD L; CP &r = P; r.m_v.f_Insert([&] { (void)L; }); } // W by a name
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p17(CP &_o) { CD L; _o.m_v.f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q01() { CP P; CD L; CD *p = g_b ? &L : &g_D; P.m_v.f_Insert([p] { (void)p; }); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q02() { CP P; CD L; CD *p = &g_D; p = &L; P.m_v.f_Insert([p] { (void)p; }); } // W assigned
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q04() { CP P; CD L; CKeeper K(L); P.m_v.f_Insert([K] { (void)K; }); } // W a keeper by copy
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void q06() { CP P; CD L; auto l = [&] { (void)L; }; P.m_v.f_Insert([l] { l(); }); } // W a closure by copy
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void q07() { CP P; CD L; auto l = [&] { (void)L; }; P.m_v.f_Insert([&l] { l(); }); } // W a closure by reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q08() { CP P; CD L; CD *p = &L; P.m_v.f_Insert([&p] { (void)p; }); } // W a pointer by reference
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q09() { CP P; CPlain L; P.m_v.f_Insert([p = &L.m_d] { (void)p; }); } // W a part
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q10() { CP P; CD L[2]; P.m_v.f_Insert([p = &L[1]] { (void)p; }); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q11() { CP P; CD L; CD *p = &L; CD *&r = p; P.m_v.f_Insert([r] { (void)r; }); } // W through both
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q12(CD *_p) { CP P; CD L; _p = &L; P.m_v.f_Insert([_p] { (void)_p; }); } // W a parameter pointed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what refers to it is kept here in '_p', which is declared in a scope enclosing 'L''s and can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q13() { CP P; CD L; FFn F = [&] { (void)L; }; P.m_v.f_Insert([F] { (void)F; }); } // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q14() { CP P; CD L; auto l = [&] { CD &r = L; P.m_v.f_Insert([&r] { (void)r; }); }; l(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q15() { CP P; CD *p; { CD L; p = &L; P.m_v.f_Insert([p] { (void)p; }); } } // W an inner scope
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but what refers to it is kept here in 'P', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c01() { CD L; CP P; P.m_v.f_Insert([p = &L] { (void)p; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c02() { CD L; CP P; P.m_v.f_Insert([&r = L] { (void)r; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c03() { CD L; CD &r = L; CP P; P.m_v.f_Insert([&r] { (void)r; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c04() { CD L; CP P; CD *p = &L; P.m_v.f_Insert([p] { (void)p; }); } // W known false until 7.2.1g: the pointer itself is copied
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c05(CD *_p, CD &_r) { CP P; P.m_v.f_Insert([_p, &_r] { (void)_p; (void)_r; }); } // C parameters
void c06() { CP P; static CD S; P.m_v.f_Insert([p = &S] { (void)p; }); } // C
void c07() { CP P; int n = 1; CPlain D; P.m_v.f_Insert([n, D, m = n + 1] { (void)n; (void)m; (void)D; }); } // C values
void c08() { CD L; CP P; CKeeper const K(L); P.m_v.f_Insert([K] { (void)K; }); } // W known false until 7.2.1g: an unchanged keeper
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void c10() { CP P; P.m_v.f_Insert([p = (CD *)nullptr, s = "x"] { (void)p; (void)s; }); } // C
void c11() { CD L; CP P; P.m_v.f_Insert([k = CKeeper(L)] { (void)k; }); } // C
void c12() { CD L; CKeeper K(L); CP P; P.m_v.f_Insert([K] { (void)K; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
struct CMe { CD m_D; void f_1() { CP P; P.m_v.f_Insert([this, p = &m_D] { (void)m_D; (void)p; }); } }; // C the object of the function
void c14() { CP P; int n = 1; P.m_v.f_Insert([&n] { (void)n; }); } // W a number by reference
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c15() { CD L; CP P; int k = 0; CD *p = &L; P.m_v.f_Insert([p, k] { (void)p; (void)k; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
