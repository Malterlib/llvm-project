// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, F2 (the fourth engine audit): a view of an annotated slot is followed only if, where it is formed, it
// is an exact place under a named root (a frame object, This, a parameter's referent, a global); otherwise it leaves
// where it is formed.
#include "malterlib-actor-phase.h"
// Attack 2: which object roots lose the declaration through *&.
inline constexpr int gc_X = 1;
struct CBase { DMibStaticStorage int const *m_p = &gc_X; };
CBase *g_pB;
CBase *fg_Get();
CBase &fg_GetRef();
void v1(int const *_pF) { *&g_pB->m_p = _pF; } // B loaded from a global
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v2(int const *_pF) { CBase *p = new CBase; *&p->m_p = _pF; } // B heap
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v3(int const *_pF, void *_pV) { *&static_cast<CBase *>(_pV)->m_p = _pF; } // B cast from void*
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v4(int const *_pF, CBase *_pB) { *&(_pB + 1)->m_p = _pF; } // B pointer arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v5(int const *_pF) { *&fg_GetRef().m_p = _pF; } // B reference result
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v6(int const *_pF, CBase **_ppB) { *&(*_ppB)->m_p = _pF; } // B loaded through a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v7(int const *_pF, __INTPTR_TYPE__ _i) { *&reinterpret_cast<CBase *>(_i)->m_p = _pF; } // B from an integer
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v8(int const *_pF) { CBase *p = fg_Get(); (&p->m_p)[0] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void v9(int const *_pF) { CBase *p = fg_Get(); int const **pp = &p->m_p; *pp = _pF; } // B control: formation
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v10(int const *_pF, bool _b) { CBase *p = fg_Get(); int const *q = nullptr; (_b ? p->m_p : q) = _pF; } // B conditional of lvalues
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
