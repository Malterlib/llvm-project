// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R67 / R68 in the body of a closure in place: a whole local integer given to a call isn't what a pointer to another type refers
// to, also when the closure captures it, by reference or by copy. A member or an element captured by reference is no whole
// local, and a `void *` may be the integer. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CNode { int m_V; CNode *m_pNext; };
struct CPair { int m_a = 0; int m_b[2] = {}; };
CNode *fg_ByReference(int &_i);
CNode *fg_ByPointer(int *_p);
void *fg_Memory(int &_i);
inline CNode *g_pNode;
inline void *g_pMemory;
template <typename F> void fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
void f_c1() { int x = 1; g_pNode = fg_ByReference(x); } // C direct
void f_c2() { int x = 1; auto l = [&] { g_pNode = fg_ByReference(x); }; l(); } // C
void f_c3() { int x = 1; fg_InPlace([&] { g_pNode = fg_ByReference(x); }); } // C
void f_c4() { int x = 1; [x]() mutable { g_pNode = fg_ByPointer(&x); }(); } // C its own copy
void f_c5() { int x = 1; [c = x]() mutable { g_pNode = fg_ByReference(c); }(); } // C
void f_c6() { int x = 1; int &r = x; auto l = [&] { g_pNode = fg_ByReference(r); }; l(); } // C another name of a whole local
void f_c7(int _n) { auto l = [&] { g_pNode = fg_ByPointer(&_n); }; l(); } // C a parameter by value
void f_c8() { int x = 1; auto l = [&] { auto m = [&] { g_pNode = fg_ByReference(x); }; m(); }; l(); } // C two deep
void f_c9() { int x = 1; [&r = x] { g_pNode = fg_ByReference(r); }(); } // C an init capture by reference of a whole local
void f_w1() { int x = 1; auto l = [&] { g_pMemory = fg_Memory(x); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w2() { CPair P; int &r = P.m_a; auto l = [&] { g_pNode = fg_ByReference(r); }; l(); } // W a member by its name
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w3() { CPair P; [&c = P.m_b[1]] { g_pNode = fg_ByReference(c); }(); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w4() { CPair P; auto l = [&] { g_pNode = fg_ByReference(P.m_a); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f_w5() { CPair P; [P]() mutable { g_pNode = fg_ByReference(P.m_a); }(); } // W a member of the closure's copy
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
