// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A const view that a closure in place takes the const from is the same site as the direct form: its parameters are what each
// call gives, its captures the variables (R39, R58 (c)).
#include "malterlib-cast-away-const.h"
struct CD { int m_V = 0; };
void f_1(CD const &_r) { [](CD const &_d) { const_cast<CD &>(_d).m_V = 1; }(_r); } // W [9.2.4] given the caller's const
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: const is taken away here from what '_d' refers to, which its callers may give as const; declare '_d' DMibCastsAwayConst so that they give on{{.*}}
void f_2(CD const &_r) { auto f = [&] { const_cast<CD &>(_r).m_V = 1; }; f(); } // W [9.2.4] captured
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: const is taken away here from what '_r' refers to, which it may have been given as const; take the const away where it is given its value, o{{.*}}
void f_3(CD const &_r) { CD Local; auto f = [](CD const &_d) { const_cast<CD &>(_d).m_V = 1; }; f(Local); f(_r); } // W [9.2.4] one of the calls
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: const is taken away here from what '_d' refers to, which its callers may give as const; declare '_d' DMibCastsAwayConst so that they give on{{.*}}
