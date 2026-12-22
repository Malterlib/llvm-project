// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in place keeps of its maker's locals is judged in every form the direct code is, and so is what it stores into a
// variable of its maker that the maker then keeps (3.3.2, 2.1.5, R40); its result is what its body returns, never a view of the
// closure (3.3.4). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "mal250-in-place-std.h"
void fg_Do();
inline int const *g_q;
struct CV { int const *m_p = nullptr; };
inline CV g_V;
void a02() { int L[4]; auto l = [&] { g_q = L + 1; }; l(); } // W pointer arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { int L[4]; auto l = [&] { g_q = &L[1] + 1; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { int L = 0; auto l = [&] { g_q = (fg_Do(), &L); }; l(); } // W comma
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { int L = 0; auto l = [&] { g_V = CV{&L}; }; l(); } // W aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a06() { int L = 0; auto l = [&] { g_V = {&L}; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a10() { int L = 0; auto l = [&] { g_q = ({ &L; }); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17() { int L = 0; int const *p = nullptr; auto s = [&] { p = &L; }; p = nullptr; s(); [&] { g_q = p; }(); } // W set by a closure called between
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { int L[4]; int const *p = L; auto l = [&] { g_q = p++; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a36() { int L = 0; int const *p; auto l = [&](int const *&o) { o = &L; }; std::invoke(l, p); g_q = p; } // W out parameter through invoke
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a37() { int L = 0; int const *p; auto l = [&](int const *&o) { o = &L; }; l(p); g_q = p; } // W out parameter
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a40() { int L = 0; int const *p = nullptr; auto l = [&] { p = &L; }; l(); g_q = p; } // W set in the closure, kept by the maker
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a42() { int const *p = nullptr; { int L = 0; auto l = [&] { p = &L; }; l(); g_q = p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c1() { int L = 0; int const *p = nullptr; auto l = [&] { p = &L; }; p = nullptr; g_q = p; l(); } // C kept before it is set
void f_c2() { static int s_L = 0; int const *p = nullptr; auto l = [&] { p = &s_L; }; l(); g_q = p; } // C
void f_c3() { int L = 0; auto l = [&] { return &g_V; }; g_q = l()->m_p; (void)L; } // C what the body returns, not the closure
void f_c4() { auto l = [&]() -> CV & { return g_V; }; CV *p = &l(); g_q = p->m_p; } // C
