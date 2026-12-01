// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, F2 (the fourth engine audit): a view of an annotated slot is followed only if, where it is formed, it
// is an exact place under a named root (a frame object, This, a parameter's referent, a global); otherwise it leaves
// where it is formed.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
struct CBase { DMibStaticStorage int const *m_p = &gc_X; };
CBase *fg_Get();
void w1(int const *_pF, bool _b) { CBase *p = fg_Get(); int const *q = nullptr; int const *&r = _b ? p->m_p : q; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w2(int const *_pF, bool _b) { int const *q = nullptr; int const *&r = _b ? fg_Get()->m_p : q; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w3(int const *_pF, bool _b) { int const *q = nullptr; (_b ? fg_Get()->m_p : q) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w4(int const *_pF) { int const *&r = fg_Get()->m_p; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w5(int const *_pF) { [&](int const *&_r) { _r = _pF; }(fg_Get()->m_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w6(int const *_pF) { ([&]() -> int const *& { return fg_Get()->m_p; }()) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w7(int const *_pF) { *[&]() { return &fg_Get()->m_p; }() = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w8(int const *_pF) { *({ &fg_Get()->m_p; }) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w9(int const *_pF) { *(0, &fg_Get()->m_p) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
