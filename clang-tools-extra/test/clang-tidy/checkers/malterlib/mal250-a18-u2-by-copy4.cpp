// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p3e.cpp, U2): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
void fg_TakePP(int const **_pp);
void m1(int const *_pF) { int const **pp = &g_p; *[=] { return pp; }() = _pF; } // B global, returned and written
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m2(S &_s, int const *_pF) { int const **pp = &_s.m_p; *[=] { return pp; }() = _pF; } // B parameter's referent
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m3(S &_s) { int const **pp = &_s.m_p; fg_TakePP([=] { return pp; }()); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m4(int const *_pF) { int const **pp = &g_p; [=]() mutable { int const **q = pp; *q = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m5(int const *_pF) { int const **pp = &g_p; [=] { fg_TakePP(pp); (void)_pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m6(int const *_pF) { int const **pp = &g_p; [pp, _pF] { auto &&r = *pp; r = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
