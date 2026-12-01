// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1s.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(a): a view in an exact local across a suspension; a resume callback writing through a captured view.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
TCFuture<int> fg_Wait();
TCFuture<int> s1(int const *_pF) { int const **pp = &g_p; co_await fg_Wait(); *pp = _pF; co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
TCFuture<int> s2(int const *_pF) { int const **pp = &g_p; int const **qq = pp; co_await fg_Wait(); *qq = _pF; co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
TCFuture<int> s3(int const *_pF) { int const **pp = &g_p; auto Guard = co_await fg_OnResume([&]() -> CExceptionPointer { *pp = _pF; return nullptr; }); co_await fg_Wait(); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int> s4(DMibStaticStorage int const *_pA, int const *_pF) { int const **pp = &_pA; co_await fg_Wait(); *pp = _pF; co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
TCFuture<int> s5(int const *_pF) { struct { int const **m_pp; } s{&g_p}; co_await fg_Wait(); *s.m_pp = _pF; co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
