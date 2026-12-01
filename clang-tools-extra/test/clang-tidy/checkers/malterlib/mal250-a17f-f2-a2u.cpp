// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, F2 (the fourth engine audit): a view of an annotated slot is followed only if, where it is formed, it
// is an exact place under a named root (a frame object, This, a parameter's referent, a global); otherwise it leaves
// where it is formed.
#include "malterlib-actor-phase.h"
// Attack 2: address of an annotated member of an object known only as a call's result (Unknown), dereferenced in place.
inline constexpr int gc_X = 1;
struct CBase { DMibStaticStorage int const *m_p = &gc_X; };
CBase *fg_Get();
struct COwner { CBase *m_pB; CBase m_B; DMibStaticStorage int const *m_p = &gc_X; void f1(int const *_pF); void f2(int const *_pF, bool _b); void f3(int const *_pF); };
COwner *fg_Owner();
void fg_Need(DMibStaticStorage int const *_p);
void u1(int const *_pF, bool _b) { CBase *p = fg_Get(); int const *q = nullptr; *(_b ? &p->m_p : &q) = _pF; } // B conditional idiom
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:104: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u2(int const *_pF, bool _b) { int const *q = nullptr; *(_b ? &fg_Get()->m_p : &q) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void COwner::f1(int const *_pF) { *&m_pB->m_p = _pF; } // B member pointer loaded from memory
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void COwner::f2(int const *_pF, bool _b) { int const *q = nullptr; *(_b ? &m_pB->m_p : &q) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void COwner::f3(int const *_pF) { *&m_p = _pF; } // B this
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u3(int const *_pF) { CBase *p = fg_Get(); int const *&r = (&p->m_p)[0]; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void u4(int const *_pF, bool _b) { CBase *p = fg_Get(); int const *q = nullptr; int const *&r = *(_b ? &p->m_p : &q); r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:104: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void u5(int const *_pF) { COwner *p = fg_Owner(); *&p->m_B.m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u6(int const *_pF) { COwner *p = fg_Owner(); *&p->m_pB->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u7(int const *_pF, int _n) { CBase *p = fg_Get(); *&p[_n].m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u8(int const *_pF) { CBase *p = fg_Get(); if (!p) return; *&p->m_p = _pF; } // B null-tested first
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void u9(int const *_pF) { CBase *p = fg_Get(); fg_Need(*&p->m_p); (void)_pF; } // C read through *&
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void u10(CBase *_pB, int const *_pF) { CBase *p = _pB->m_p ? _pB : fg_Get(); *&p->m_p = _pF; } // B join of param and unknown
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
