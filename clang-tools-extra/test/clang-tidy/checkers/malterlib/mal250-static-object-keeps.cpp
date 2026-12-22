// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A static or thread_local variable never ends (7.5.6): an object that keeps what its constructor is given keeps a local beyond the
// function when it is one, written directly, in a closure in place, or given through what a closure gives. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CKeepRef { CKeepRef(DMibKeepsArgument int &_r) : m_p(&_r) {} int *m_p; };
struct CKeepPtr { CKeepPtr(DMibKeepsArgument int *_p) : m_p(_p) {} int *m_p; };
struct CReads { CReads(int const &_r) : m_v(_r) {} int m_v; };
inline int g_i;
void f_d1() { int L = 0; static CKeepRef s_K(L); (void)s_K; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_d2() { int L = 0; thread_local CKeepRef t_K(L); (void)t_K; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_d3() { int L = 0; static CKeepPtr s_K(&L); (void)s_K; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_d4() { int L = 0; static CReads s_K(L); (void)s_K; } // C keeps nothing
void f_d5() { static int s_L = 0; static CKeepRef s_K(s_L); static CKeepRef s_G(g_i); (void)s_K; (void)s_G; } // C neither ends
void f_d6() { int L = 0; CKeepRef K(L); (void)K; } // C ends first
void f_c1() { int L = 0; auto l = [&]() -> int & { return L; }; static CKeepRef s_K(l()); (void)s_K; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_c2() { int L = 0; auto l = [&]() -> int & { return L; }; auto m = [&]() -> decltype(auto) { return l(); }; static CKeepRef s_K(m()); (void)s_K; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_c3() { int L = 0; auto l = [&] { static CKeepRef s_K(L); (void)s_K; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_c4() { int L = 0; [&, &c = L] { static CKeepRef s_K(c); (void)s_K; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_c5() { int L = 0; auto l = [&](int &r) { static CKeepRef s_K(r); (void)s_K; }; l(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_c6() { int L = 0; auto l = [&] { CKeepRef K(L); (void)K; }; l(); } // C
