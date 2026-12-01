// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, F2 (the fourth engine audit): a view of an annotated slot is followed only if, where it is formed, it
// is an exact place under a named root (a frame object, This, a parameter's referent, a global); otherwise it leaves
// where it is formed.
#include "malterlib-actor-phase.h"
// Attack 2: a sink written as *& of an annotated member or variable.
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
struct CBase { DMibStaticStorage int const *m_p = &gc_X; };
struct CDer : CBase { int m_i = 0; };
CDer *fg_GetDer();
CBase g_Base;
void fg_Need(DMibStaticStorage int const *_p);
void k1(int const *_pF) { CDer *p = fg_GetDer(); *&p->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k2(int const *_pF) { *&fg_GetDer()->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k3(int const *_pF) { *&g_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k4(int const *_pF) { *&g_Base.m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k5(int const *_pF) { CBase b; *&b.m_p = _pF; fg_Need(b.m_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k6(int const *_pF) { CBase *p = fg_GetDer(); (&p->m_p)[0] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k7(int const *_pF) { CBase *p = fg_GetDer(); *(&p->m_p) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k8(int const *_pF) { CBase *p = fg_GetDer(); *__builtin_addressof(p->m_p) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k9(int const *_pF) { CBase *p = fg_GetDer(); int const **pp = &p->m_p; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k10(int const *_pF) { CBase *p = fg_GetDer(); int const *&r = *&p->m_p; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:69: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k11(int const *_pF) { CBase *p = fg_GetDer(); *&*&p->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k12(int const *_pF) { *&*&g_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k13() { CBase *p = fg_GetDer(); fg_Need(*&p->m_p); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
