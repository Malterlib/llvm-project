// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Assignment 91 item 3, design B: a local given by reference or pointer to const is lent for the call by the callee's
// declaration (the axiom of RULES §0: a parameter by reference or pointer to const not declared DMibKeepsArgument
// keeps nothing), with a body or not; the axiom is checked in the callee's own body with the option
// KeptConstParameters (default off: on the real tree it reports 1,168 places): what it designates kept where it can be
// read after the call is reported there. W: reported with the option; C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline CD const *g_pKept = nullptr;
struct CView { CView(CD const &_r) : m_r(_r) {} CD const &m_r; }; // W kept in a member
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:42: warning: '_r' is given by reference to const, which callers trust not{{.*}}
struct CPtr { CPtr(CD const *_p) : m_p(_p) {} CD const *m_p; }; // W kept in a member (pointer)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: '_p' is given by pointer to const, which callers trust not t{{.*}}
void f1(CD const &_r) { g_pKept = &_r; } // W kept in a global
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:35: warning: '_r' is given by reference to const, which callers trust not{{.*}}
CD const &f2(CD const &_r) { return _r; } // W returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_r' is given by reference to const, which callers trust not{{.*}}
int f3(CD const &_r) { return _r.m_V; } // C a value
void f4(CD const &_r) { CD const *p = &_r; (void)p->m_V; } // C a local
void f5(DMibKeepsArgument CD const &_r) { g_pKept = &_r; } // C declared
template <typename F> void fg_Keep(F &&_f) { static F s_f = static_cast<F &&>(_f); (void)s_f; }
void f6(CD const &_r) { fg_Keep([&_r] { (void)_r; }); } // W captured by a closure that leaves
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:35: warning: '_r' is given by reference to const, which callers trust not{{.*}}
void f7(CD const &_r) { [&_r] { (void)_r; }(); } // C in place
void fg_Keeps(DMibKeepsArgument CD const &_r);
void f8(CD const &_r) { fg_Keeps(_r); } // W given to one that keeps
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:34: warning: '_r' is given by reference to const, which callers trust not{{.*}}
void f9(CD const *_p) { g_pKept = _p; } // W pointer kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:35: warning: '_p' is given by pointer to const, which callers trust not t{{.*}}
