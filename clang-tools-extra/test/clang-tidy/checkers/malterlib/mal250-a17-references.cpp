// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U6): a reference declaration that carries
// the annotation is never folded: its binding is a sink.
#include "malterlib-actor-phase.h"
int const g_Value = 0;
int const *fg_Heap();
int const &fg_HeapRef();
void fg_TakeRef(DMibStaticStorage int const &_r);
struct S { int m_X = 0; };
void f1() { DMibStaticStorage int const &r = 5; fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f2() { int Local = 0; DMibStaticStorage int const &r = Local; fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f3() { DMibStaticStorage int const &r = *fg_Heap(); fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f4() { DMibStaticStorage int const &r = fg_HeapRef(); fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f5(S const &_s) { DMibStaticStorage int const &r = _s.m_X; fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f6() { S Local; DMibStaticStorage int const &r = Local.m_X; fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void f7() { DMibStaticStorage int const &r = g_Value; fg_TakeRef(r); }
void f8(int const &_r) { DMibStaticStorage int const &r = _r; fg_TakeRef(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
