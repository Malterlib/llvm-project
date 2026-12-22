// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A holder that is made WITH the closure (given to its constructor) holds it from its declaration on: what is done with it after
// that is judged as for one the closure is put into later (DEFINITION-2 7.5.3). W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CFo { template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(); CFo(CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); CFo m_f; };
inline CFo g_f; inline CV g_V;
void fg_Take(CV &&);
void fg_Swap2(CV &, CV &);
void fg_A() { CD L; CV C([&] { (void)L; }); g_V = C; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_B() { CD L; CV C([&] { (void)L; }); g_f = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_C() { CD L; CFo f([&] { (void)L; }); g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
CV fg_D() { CD L; CV C([&] { (void)L; }); return C; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_E() { CD L; CV C([&] { (void)L; }); fg_Swap2(C, g_V); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_F() { CD L; CV C{[&] { (void)L; }}; throw C; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_G() { CD L; CV C([&] { (void)L; }); C.m_f(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_H() { CD L; for (int i = 0; i < 2; ++i) { fg_Swap2(g_V, g_V); CV C([&] { (void)L; }); g_V = C; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_I() { CD L; CFo f = [&] { (void)L; }; g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
