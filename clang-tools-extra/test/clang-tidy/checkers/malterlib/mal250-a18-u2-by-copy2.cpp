// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p3c.cpp, U2): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// The by-copy capture of a view by a closure that is spliced: more forms.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_TakePP(int const **_pp);
TCFuture<int> fg_Wait();
struct C { DMibStaticStorage int const *m_p = &gc_X; void f(int const *_pF); void g(int const *_pF); };
// f1: a member's slot by an init-capture
void C::f(int const *_pF) { [pp = &m_p, _pF] { *pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f2: a parameter's slot
void f2(DMibStaticStorage int const *_pA, int const *_pF) { [pp = &_pA, _pF] { *pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f3: a resume registration with a by-copy capture of the view
TCFuture<int> f3(int const *_pF) { int const **pp = &g_p; auto G = co_await fg_OnResume([pp, _pF]() -> CExceptionPointer { *pp = _pF; return nullptr; }); co_await fg_Wait(); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f4: the view by copy, nested in-place lambdas
void f4(int const *_pF) { int const **pp = &g_p; [=] { [=] { *pp = _pF; }(); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f5: a by-copy capture of a reference to the slot (captures the referent's value? no: captures a copy of the pointer object)
void f5(int const *_pF) { int const *&r = g_p; [r, _pF]() mutable { r = _pF; }(); } // C: the copy is written, not g_p
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f6: the view passed as an in-place lambda's parameter by value (not a capture)
void f6(int const *_pF) { [](int const **_pp, int const *_p) { *_pp = _p; }(&g_p, _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// f7: by-copy capture via [=] of this's member through this pointer: this captured, m_p a member: sink by declaration
void C::g(int const *_pF) { [=, this] { m_p = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// f8: the view stored in a by-copy capture, the lambda stored in a local and called once
void f8(int const *_pF) { int const **pp = &g_p; auto l = [=] { *pp = _pF; }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
