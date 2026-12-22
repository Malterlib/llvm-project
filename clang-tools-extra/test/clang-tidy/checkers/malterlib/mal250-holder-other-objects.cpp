// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What another object is given by the holder's member functions, assignments and copies. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CVd { CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); bool f_Same(CVd const &_o) const; }; inline CVd g_Vd; void fg_Swap(CVd &, CVd &); struct CVt { CFo m_f; template <typename F2> void f_Insert(DMibKeepsArgument F2 &&_f); void f_Run(); }; inline CVt g_Vt; void fg_Swap(CVt &, CVt &);
// Written copy (CV): undeclared
void d01() { CD L; CV A; CV D; D.f_Insert(F); A = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d02() { CD L; CV A; CV &r = A; CV D; D.f_Insert(F); r = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d03() { CD L; CV D; D.f_Insert(F); CV A; A = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d04() { CD L; CV D; D.f_Insert(F); CV A(D); } // W a local constructed from it, not followed yet
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void d05() { CD L; CV D; D.f_Insert(F); CV A = D; A.f_Run(); } // W a local constructed from it, not followed yet
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// Copied by the compiler
void e01() { CD L; CVd A; CVd D; D.f_Insert(F); A = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e02() { CD L; CVd A; CVd &r = A; CVd D; D.f_Insert(F); r = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e04() { CD L; CVd D; D.f_Insert(F); CVd A(D); } // W a local constructed from it, not followed yet
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The order of a swap, with a named function object
void s01() { CD L; TCFunction<void ()> f = F; CVd C; fg_Swap(C, g_Vd); C.f_Insert(f); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void s02() { CD L; TCFunction<void ()> f = F; CVt C; fg_Swap(C, g_Vt); C.f_Insert(f); } // C
inline void s03() { CD L; CVt C; fg_Swap(C, g_Vt); C.f_Insert(F); } // C
inline void s04() { CD L; auto l = F; CVt C; fg_Swap(C, g_Vt); C.f_Insert(l); } // C
// Read with another one to const
void c01() { CD L; CVd C; C.f_Insert(F); if (C.f_Same(g_Vd)) ++g_n; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
