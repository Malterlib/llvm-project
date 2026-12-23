// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A result is dropped wherever the value of the full expression is: what it could refer to ends no sooner (R252). C, but for a12 and a13: a written closure at a reference parameter is judged at the call.
#include "mal250-closure-own-root.h"
#ifndef DMibForwardsArgument
#define DMibForwardsArgument [[clang::annotate("malterlib-forwards-argument")]]
#endif
bool fg_B(); struct CHold { CD const *m_p; CHold(DMibKeepsArgument CD const &_d); ~CHold(); }; CHold fg_Reg(DMibForwardsArgument CD const &_d); template <typename F> F const &fg_Give(DMibReturnsPart() F const &_f) { return _f; } template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
void a01() { CD L; auto k = [&] { fg_Reg(L); }; k(); } // C a statement
void a02() { CD L; auto k = [&] { if (fg_B()) fg_Reg(L); }; k(); } // C if, no braces
void a03() { CD L; auto k = [&] { if (fg_B()) { fg_Reg(L); } }; k(); } // C braces
void a04() { CD L; auto k = [&] { if (fg_B()) g_n = 1; else fg_Reg(L); }; k(); } // C else
void a05() { CD L; auto k = [&] { for (int i = 0; i < 2; ++i) fg_Reg(L); }; k(); } // C for
void a06() { CD L; auto k = [&] { while (fg_B()) fg_Reg(L); }; k(); } // C while
void a07() { CD L; auto k = [&] { fg_Reg(L), g_n = 1; }; k(); } // C a comma
void a08() { CD L; auto k = [&] { for (fg_Reg(L);fg_B(); fg_Reg(L)) {} }; k(); } // C for's parts
void a09() { CD L; auto k = [&] { switch (g_n) { case 1: fg_Reg(L); break; default: fg_Reg(L); } }; k(); } // C labels
void a10() { CD L; fg_Run([&] { if (fg_B()) fg_Reg(L); }); } // C a runner
void a11() { CD L; if (fg_B()) fg_Reg(L); } // C direct
void a12() { CD L; if (fg_B()) fg_Give([&] { g_n = L.m_V; }); } // C direct, a closure
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CD L; for (int r = 0; r < 2; ++r) fg_Give([&] { g_n = L.m_V + r; }); } // C direct, a closure
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'r' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CD L; auto k = [&] { if (fg_B()) fg_Give([&] { g_n = L.m_V; }); }; k(); } // C nested, a closure
