// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U3): an object copied from itself, or
// from another not yet declared, gives its annotated members no value.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CSub { DMibStaticStorage int const *m_p = &gc_X; };
void f1() { CSub s = s; fg_Need(s.m_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
void f2() { CSub s{s}; fg_Need(s.m_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct CD1 { CD1(int) : m_Before(m_Before) { fg_Need(m_Before.m_p); } CSub m_Before; };
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct CD2 { CD2(int) : m_Before(m_After) { fg_Need(m_Before.m_p); } CSub m_Before; CSub m_After; };
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
