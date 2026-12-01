// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 4 (F4, the fourth engine audit's var/r/a4c.cpp): the same, refused by a variably modified type.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
S g_S;
void c1(int const *_pF) { g_S = S(_pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c2(int const *_pF) { auto &[p] = g_S; p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c3(int const *_pF, int _n) { int Vla[_n]; (void)Vla; g_S = S(_pF); } // B refused by a VLA
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'c3' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void c4(int const *_pF, int _n) { int Vla[_n]; (void)Vla; auto &[p] = g_S; p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'c4' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void c5(int const *_pF, int _n) { int Vla[_n]; (void)Vla; g_S = S{_pF}; } // B control
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'c5' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
