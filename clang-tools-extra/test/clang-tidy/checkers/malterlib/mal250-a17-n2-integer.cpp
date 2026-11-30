// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N2: a view in a reference member, of an annotated local, as an integer,
// an integer in a struct, a void pointer.
#include "malterlib-actor-phase.h"
// Mechanism 2, part f: more carriers of a view that leave by a trivial copy.
struct S { DMibStaticStorage int const *m_p = nullptr; };
struct CRef { int const *&m_r; };
struct CView { int const **m_pp; };
void fg_TakeRef(CRef _r);
void fg_TakeView(CView _v);
void fg_TakeInt(__INTPTR_TYPE__ _i);
void fg_TakeVoid(void *_p);
void m1(S &_s) { CRef r{_s.m_p}; fg_TakeRef(r); } // B reference member
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m2() { DMibStaticStorage int const *p = nullptr; CView v{&p}; fg_TakeView(v); (void)p; } // B annotated local
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void m3(S &_s) { __INTPTR_TYPE__ i = (__INTPTR_TYPE__)&_s.m_p; fg_TakeInt(i); } // B view as an integer, given
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void m4(S &_s) { void *pv = &_s.m_p; fg_TakeVoid(pv); } // B view as void *, given
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CIntView { __INTPTR_TYPE__ m_i; };
void fg_TakeIntView(CIntView _v);
void m5(S &_s) { CIntView v{(__INTPTR_TYPE__)&_s.m_p}; fg_TakeIntView(v); } // B integer in a struct
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
