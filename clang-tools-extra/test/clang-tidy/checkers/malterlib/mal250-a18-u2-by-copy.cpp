// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p3b.cpp, U2): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// P3/P1: a view carried by a by-copy capture of a lambda called in place.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
void fg_TakePP(int const **_pp);
void fg_Need(DMibStaticStorage int const *_p);
int const **g_ppStore;
struct W { int const **m_pp; };
// e1: by-copy capture returned, then handed out
void e1() { int const **pp = &g_p; int const **qq = [=] { return pp; }(); fg_TakePP(qq); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e2: by-copy capture handed out inside the lambda
void e2() { int const **pp = &g_p; [=] { fg_TakePP(pp); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e3: by-copy capture written through inside the lambda
void e3(int const *_pF) { int const **pp = &g_p; [=] { *pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e4: init-capture by copy of the view
void e4(int const *_pF) { [q = &g_p, _pF] { *q = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e4b() { [q = &g_p] { fg_TakePP(q); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e4c() { int const **r = [q = &g_p] { return q; }(); fg_TakePP(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e5: by-copy capture stored into a global inside the lambda
void e5() { int const **pp = &g_p; [pp] { g_ppStore = pp; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e6: a struct holding the view captured by copy
void e6(int const *_pF) { W w{&g_p}; [w, _pF] { *w.m_pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e6b() { W w{&g_p}; [w] { fg_TakePP(w.m_pp); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e7: a mutable lambda whose by-copy capture is reassigned, then returned
void e7() { int const **pp = nullptr; int const **r = [pp]() mutable { pp = &g_p; return pp; }(); fg_TakePP(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e8: by-copy capture of a local holding a non-static value, given to an annotated parameter
void e8() { int L = 0; int const *p = &L; [p] { fg_Need(p); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e8b() { int L = 0; int const *p = &L; int const *q = [p] { return p; }(); fg_Need(q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e8c() { int L = 0; [p = &L] { fg_Need(p); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e8d() { int L = 0; int const *p = &gc_X; [p, &L]() mutable { p = &L; fg_Need(p); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e8e() { int L = 0; int const *p = &gc_X; auto q = [p, &L]() mutable { p = &L; return p; }(); fg_Need(q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// e9: a generic lambda called in place
void e9() { int const **pp = &g_p; [=](auto) { fg_TakePP(pp); }(0); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// e10: a lambda with a by-copy capture called through std::invoke-like immediate call of a copy
void e10() { int const **pp = &g_p; auto l = [=] { return pp; }; fg_TakePP(l()); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
