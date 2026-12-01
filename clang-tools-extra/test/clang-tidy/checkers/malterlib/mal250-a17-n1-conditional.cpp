// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0, after the second audit (N1): a load through several
// places is evaluated per place and joined; one arm of a conditional naming
// an annotated declaration says nothing of the other (`p ? p : pDefault`).
#include "malterlib-actor-phase.h"
// Mechanism 1, part c: an lvalue conditional (a place register) naming an annotated and an unannotated place.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
int const *g_pPlain = nullptr;
struct S { DMibStaticStorage int const *m_p = nullptr; };
struct T { int const *m_p = nullptr; };
void e1(bool _b, int const *_pF) { fg_Need(_b ? g_p : _pF); } // B: _pF when !_b
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e2(bool _b) { fg_Need(_b ? g_p : g_pPlain); } // B: g_pPlain unproven
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e3(bool _b, S const &_s, T const &_t) { fg_Need(_b ? _s.m_p : _t.m_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e4(bool _b, int const *_pF) { int Local = 0; int const *q = &Local; fg_Need(_b ? g_p : q); } // B: &Local
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e5(bool _b, DMibStaticStorage int const *_pA, int const *_pF) { fg_Need(_b ? _pA : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e6(bool _b, int const *_pF) { int const *const &r = _b ? g_p : _pF; fg_Need(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e7(bool _b, int const *_pF) { S s; s.m_p = _b ? g_p : _pF; (void)s; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
DMibStaticStorage int const *e8(bool _b, int const *_pF) { return _b ? g_p : _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'e8' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; re{{.*}}
void e9(bool _b, int const *_pF) { int Local = 0; int const *q = nullptr; (_b ? g_p : q) = &Local; } // B: store into g_p when _b
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e10(int const *_pF) { fg_Need((_pF, g_p)); } // ok comma
void e11(bool _b, int const *_pF) { fg_Need(_b ? (g_p) : (_pF)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e12(int _i, int const *_pF) { fg_Need(_i == 0 ? g_p : _i == 1 ? _pF : g_p); } // B nested
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
