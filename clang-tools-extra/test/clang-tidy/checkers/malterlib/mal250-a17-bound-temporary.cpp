// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.4: an argument of a temporary bound call is judged by the
// value given; a temporary is judged by the value it was made with only when
// it is made for the call and never written again: one lifetime-extended by
// a reference and re-pointed through it is judged by what it holds.
#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline constexpr CD gc_D;
struct CA : CActor { TCFuture<int> f_Take(DMibStaticStorage CD const *_p); };
void f1(TCActor<CA> A) { CD Local; CD const *&&r = &gc_D; r = &Local; (void)A(&CA::f_Take, r); }
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f2(TCActor<CA> A) { CD const *&&r = &gc_D; (void)A(&CA::f_Take, r); }
void f3(TCActor<CA> A) { (void)A(&CA::f_Take, &gc_D); }
void f4(TCActor<CA> A) { CD Local; (void)A(&CA::f_Take, &Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
