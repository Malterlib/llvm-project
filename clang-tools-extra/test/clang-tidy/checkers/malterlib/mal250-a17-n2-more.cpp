// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N2, N3: a view thrown, given by co_return, as the second member, in an
// array member.
#include "malterlib-actor-phase.h"
// Mechanism 2, part d: views leaving by return, throw, co_return, and through other aggregates.
TCFuture<int> fg_Wait();
struct S { DMibStaticStorage int const *m_p = nullptr; };
struct CPairView { int const **m_pp; int const **m_pq; };
int const **w1(S &_s) { return &_s.m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
int const *&w2(S &_s) { return _s.m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w3(S &_s) { throw &_s.m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int const **> w4(S &_s) { co_await fg_Wait(); co_return &_s.m_p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
CPairView w5(S &_s) { int const *Other = nullptr; CPairView v{&Other, &_s.m_p}; return v; } // B (second member, and a dangling local)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CWithView { int const **m_pp = nullptr; int m_X = 0; };
void fg_TakeWV(CWithView _v);
void w6(S &_s) { CWithView v; v.m_pp = &_s.m_p; fg_TakeWV(v); } // B (DMI makes it OPEN)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CNonTrivial { int const **m_pp; CNonTrivial(int const **_pp) : m_pp(_pp) {} };
void fg_TakeNT(CNonTrivial _v);
void w7(S &_s) { CNonTrivial v(&_s.m_p); fg_TakeNT(v); } // B (memory)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w8(S &_s) { int const **a[1] = {&_s.m_p}; struct { int const **m[1]; } box{{a[0]}}; fg_TakeNT(CNonTrivial(box.m[0])); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void fg_TakeArr(int const **(&_a)[1]);
void w9(S &_s) { int const **a[1] = {&_s.m_p}; fg_TakeArr(a); } // B array by reference (taken)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CArrBox { int const **m_a[1]; };
void fg_TakeArrBox(CArrBox _b);
void w10(S &_s) { CArrBox b{{&_s.m_p}}; fg_TakeArrBox(b); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
