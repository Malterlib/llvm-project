// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 4 (F4, the fourth engine audit's var/r/a4b.cpp): a rule needs a refused body also by TYPE: a
// function that evaluates or declares something of a class with a member the rule verifies gets the "not analysed"
// warning (a structured binding and `S(x)` name no member). A function that only reads such a class is warned too.
#include "malterlib-actor-phase.h"
// Attack 4: refused functions that write an annotated member without naming it.
inline constexpr int gc_X = 1;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
S g_S;
S g_Arr[2];
struct SW { S m_S; };
SW g_SW;
void n1(int const *_pF) { void *pL = &&L; L: (void)pL; auto &[p] = g_S; p = _pF; } // B structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n1' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n2(int const *_pF) { void *pL = &&L; L: (void)pL; g_S = S(_pF); } // B parenthesized aggregate init
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n2' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n3(int const *_pF) { void *pL = &&L; L: (void)pL; S s(_pF); g_S = s; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n3' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n4(int const *_pF) { void *pL = &&L; L: (void)pL; for (auto &[p] : g_Arr) p = _pF; } // B range-for binding
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n4' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n5(int const *_pF) { void *pL = &&L; L: (void)pL; auto &[s] = g_SW; auto &[p] = s; p = _pF; } // B nested binding
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n5' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n6(int const *_pF) { void *pL = &&L; L: (void)pL; g_SW = SW{S(_pF)}; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n6' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n7(int const *_pF) { void *pL = &&L; L: (void)pL; auto [p] = g_S; (void)p; (void)_pF; } // C read only
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n7' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void n8(int const *_pF) { auto &[p] = g_S; [&] { void *pL = &&L; L: (void)pL; p = _pF; }(); } // B binding written in a refused in-place lambda
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'n8' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
void *operator new(decltype(sizeof(0)), void *_p) noexcept;
void n9(int const *_pF) { void *pL = &&L; L: (void)pL; new (&g_S) S(_pF); } // B placement new, parens
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n9' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or c{{.*}}
