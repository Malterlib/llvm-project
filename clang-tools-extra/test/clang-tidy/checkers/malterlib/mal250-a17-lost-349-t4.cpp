// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 349 t4:8: an annotated reference bound to a local
// (CONTRACTS.md §2.5.0).
#include "malterlib-actor-phase.h"
int g_X;
thread_local int t_X;
void fg_DefArg(DMibStaticStorage int const *_p = &t_X); // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct CDefault { DMibStaticStorage int const *m_p = &t_X; }; // W (a default member initializer no constructor uses is a root where it is written: Assignment 25)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
struct CStatic { DMibStaticStorage static inline int const *ms_p = &t_X; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'ms_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
void fg_1() { int Local = 0; DMibStaticStorage static int const *s_p = &Local; (void)s_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 's_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void fg_2() { int Local = 0; DMibStaticStorage int const &r = Local; (void)r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
template <class T> DMibStaticStorage T const *g_vp = &t_X; // W at instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_vp<int>' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it h{{.*}}
int fg_3() { return *g_vp<int>; }
struct CCtorBody { DMibStaticStorage int const *m_p = nullptr; CCtorBody() { m_p = &t_X; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
DMibStaticStorage int const *fg_4() { return &t_X; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'fg_4' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; {{.*}}
DMibStaticStorage int const &fg_5(int const &_x) { return _x; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'fg_5' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; {{.*}}
auto g_L = [] [[clang::annotate("malterlib-static-storage")]] () -> int const * { static thread_local int x; return &x; }; // W?
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may{{.*}}
struct CConv { DMibStaticStorage operator int const *() const { return &t_X; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'operator const int *' is declared to give what has static storage duration (DMibStaticStorage), but what it return{{.*}}
