// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 4 (F4, the fourth engine audit's var/r/a4.cpp, the functions that write an annotated member
// without naming it): each refused function gets the "not analysed" warning.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
S g_S;
// a refused function that writes an annotated member without naming it
void fg_NoName(int const *_pF) { void *pLabel = &&LN; LN: (void)pLabel; g_S = S{_pF}; } // B aggregate init by position
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'fg_NoName' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verifi{{.*}}
void fg_NoName2(int const *_pF) { void *pLabel = &&LN2; LN2: (void)pLabel; auto &[p] = g_S; p = _pF; } // B structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoName2' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
void fg_NoName3(int const *_pF) { void *pLabel = &&LN3; LN3: (void)pLabel; S s{_pF}; g_S = s; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoName3' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
struct S2 { DMibStaticStorage int const *m_a = &gc_X; int m_i = 0; };
void fg_NoName4(int const *_pF) { void *pLabel = &&LN4; LN4: (void)pLabel; S2 s{.m_i = 1}; (void)s; (void)_pF; } // C (DMI is static)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoName4' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
S fg_NoName5(int const *_pF) { void *pLabel = &&LN5; LN5: (void)pLabel; return {_pF}; } // B return braces
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'fg_NoName5' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
void fg_TakeS(S _s);
void fg_NoName6(int const *_pF) { void *pLabel = &&LN6; LN6: (void)pLabel; fg_TakeS({_pF}); } // B argument braces
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoName6' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
template <typename T> void fg_Assign(T &_d, T _v) { _d = _v; }
void fg_NoName7(int const *_pF) { void *pLabel = &&LN7; LN7: (void)pLabel; fg_Assign(*&g_S, S{_pF}); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoName7' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verif{{.*}}
