// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N1: conditionals through pointers to slots, statement expressions and
// stores into an annotated member through a conditional.
#include "malterlib-actor-phase.h"
// Mechanism 1, part d: loads through several places, one annotated.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *g_p = nullptr;
struct S { DMibStaticStorage int const *m_p = nullptr; int const *m_q = nullptr; };
void f1(bool _b, int const *_pF) { int const *q = _pF; fg_Need(*(_b ? &g_p : &q)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f2(bool _b, int const **_ppF) { fg_Need(*(_b ? &g_p : _ppF)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f3(bool _b, int const *_pF) { int const *q = _pF; int const **pp = _b ? &g_p : &q; fg_Need(*pp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f4(bool _b, S const &_s) { fg_Need(_b ? _s.m_p : _s.m_q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f5(int _i, S const &_s) { int const *const *pp = _i ? &_s.m_p : &_s.m_q; fg_Need(*pp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f6(bool _b, int const *_pF) { int const *q = _pF; fg_Need(({ _b ? g_p : q; })); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f7(bool _b, int const *_pF) { S s; s.m_p = (_b ? g_p : _pF); (void)s; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f8(bool _b, int const *_pF) { int const *q = _pF; auto &&r = _b ? g_p : q; fg_Need(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f9(bool _b, int const *_pF) { int const *q = _pF; fg_Need(NMib::fg_Move(_b ? g_p : q)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f10(bool _b, int const *_pF) { int const *q = _pF; fg_Need(static_cast<int const *const &>(_b ? g_p : q)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f11(S *_p, int const *_pF, int i) { int const *const *pp = &_p->m_p; fg_Need(*(pp + i)); } // B? pp+i may be m_q (UB? reaching m_q from &m_p+1 is UB): ok
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
