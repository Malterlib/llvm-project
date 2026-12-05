// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 3 (F3, the fourth engine audit's var/a3d.cpp): a constant pointer to an annotated DATA member is
// a formation, reported where the constant is initialized, as `&S::m_p` in a variable is (CONTRACTS.md §2.0.3).
#include "malterlib-actor-phase.h"
// Attack 3: pointers to an annotated data member formed in constant initializations.
inline constexpr int gc_X = 1;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
using PD = int const *S::*;
constexpr PD gc_pm = &S::m_p; // B
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void d1(S &_s, int const *_pF) { _s.*gc_pm = _pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
void d2(S &_s, int const *_pF) { static constexpr PD s_pm = &S::m_p; _s.*s_pm = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
void d3(S &_s, int const *_pF) { constexpr PD c_pm = &S::m_p; _s.*c_pm = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
void d4(S &_s, int const *_pF) { PD pm = &S::m_p; _s.*pm = _pF; } // B control
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
struct CT { PD m_pm; };
constexpr CT gc_T[] = {{&S::m_p}}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void d5(S &_s, int const *_pF) { _s.*gc_T[0].m_pm = _pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
