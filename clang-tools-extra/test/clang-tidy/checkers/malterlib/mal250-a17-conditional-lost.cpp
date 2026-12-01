// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0, after the second audit: only a place the solver
// lost (unknown, past a limit) takes the declaration its operand names, and
// only when every arm names it: a lifetime-extended temporary or a plain arm
// next to an annotated one is judged by what it holds (found by the
// metamorphic conditional variants).
#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline constexpr CD gc_D;
void fg_Need(DMibStaticStorage CD const *_p);
DMibStaticStorage inline CD const *g_pS = nullptr;
CD const *fg_Plain();
struct S { DMibStaticStorage CD const *m_p = nullptr; };
S *fg_Get();
void f1() { CD Local; CD const *&&r = &gc_D; r = &Local; fg_Need(r ? r : g_pS); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f2(bool b) { fg_Need(b ? fg_Get()->m_p : g_pS); } // C
void f3(bool b, CD const *_pF) { fg_Need(b ? fg_Get()->m_p : _pF); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f4(bool b) { CD const *const &r = *(fg_Plain() ? &g_pS : &g_pS); fg_Need(r); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_pS' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
