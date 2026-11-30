// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N1: the lvalue conditionals of the null tests (`g_p ? g_p : _pF`, GNU ?:).
#include "malterlib-actor-phase.h"
// Mechanism 4, part b: the conditional operator on an annotated value.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *fg_Get();
DMibStaticStorage int const *g_p = nullptr;
struct S { DMibStaticStorage int const *m_p = nullptr; };
void c1(int const *_pF) { fg_Need(g_p ? g_p : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c2(int const *_pF) { fg_Need(!g_p ? _pF : g_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c3(int const *_pF) { fg_Need(g_p == nullptr ? _pF : g_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c4(int const *_pF) { fg_Need(fg_Get() ? &gc_X : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c5(int const *_pF, S const &_s) { fg_Need(_s.m_p ? _s.m_p : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c6(int const *_pF) { int const *p = g_p ? g_p : _pF; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c7(int const *_pF) { DMibStaticStorage int const *p = g_p ? g_p : _pF; (void)p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void c8(int const *_pF) { g_p = g_p ? g_p : _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c9(int const *_pF, DMibStaticStorage int const *_pA) { fg_Need(_pA ? _pA : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c10(int const *_pF) { int Local = 0; fg_Need(g_p ? &gc_X : &Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c11(int const *_pF) { fg_Need(g_p ?: _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c12(int const *_pF) { fg_Need(fg_Get() ?: _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
DMibStaticStorage int const *c13(int const *_pF) { return g_p ? g_p : _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'c13' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; r{{.*}}
void c14(int const *_pF) { bool b = g_p; fg_Need(b ? &gc_X : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c15(int const *_pF) { fg_Need(g_p && _pF ? _pF : &gc_X); } // B: g_p non-null and _pF non-null gives _pF
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void c16(int const *_pF) { fg_Need(g_p || true ? &gc_X : _pF); } // ok
