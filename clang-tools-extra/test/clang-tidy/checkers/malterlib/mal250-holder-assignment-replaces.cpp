// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The result of an assignment to a holder may be copied on where the assignment replaces what the holder held by its declaration
// (DMibReplacesHeldValue, or one the compiler makes of such): the copy has the right side's value. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(CFo const &); CFo(CFo &&); DMibReplacesHeldValue CFo &operator=(CFo const &); void operator()() const; void *m_p; };
struct CDec { CDec(); CDec(CDec const &); DMibReplacesHeldValue CDec &operator=(CDec const &); DMibReplacesHeldValue CDec &operator=(CDec &&); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CUnd { CUnd(); CUnd(CUnd const &); CUnd &operator=(CUnd const &); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CComp { CDec m_c; int m_n; void f_Insert(DMibKeepsArgument CFo &&_f); }; struct CCompU { CUnd m_c; void f_Insert(DMibKeepsArgument CFo &&_f); };
extern CDec g_Dec; extern CUnd g_Und; extern CComp g_Comp; extern CCompU g_CompU; struct CD { int m_V; ~CD(); }; void fg_Leak(CDec &_c); extern CDec *g_pDec;
#define INS C.f_Insert([&] { (void)L; })
void c1() { CD L; CDec C; INS; CDec E; g_Dec = (C = E); } // W known false until 7.2.1g: declared
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c2() { CD L; CDec C; CDec E; g_Dec = (C = E); INS; } // W known false until 7.2.1g: and before
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c3() { CD L; CDec C; INS; CDec E((C = CDec())); g_Dec = E; } // W known false until 7.2.1g: constructed from it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c4() { CD L; CComp C; INS; CComp E; g_Comp = (C = E); } // W known false: another rule asks what an object keeps without the order, as at the pushed head
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w1() { CD L; CUnd C; INS; CUnd E; g_Und = (C = E); } // W written, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CD L; CCompU C; INS; CCompU E; g_CompU = (C = E); } // W by the compiler, of a member that isn't
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w3() { CD L; CDec C; fg_Leak(C = CDec()); INS; } // W its address, not a copy
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; CDec C; INS; g_pDec = &(C = CDec()); INS; } // W its address stored
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w5() { CD L; CDec C; INS; g_Dec = (C = C); } // W itself
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w6() { CD L; CDec C; INS; CDec E; (C = E); g_Dec = C; } // W a statement of its own: the order isn't seen
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
