// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// 7.5.3 (6): a holder that is assigned from gives its content to the target. By a written assignment that declares nothing, a member's too
// where the compiler makes it, the content can go anywhere; by a declared one it goes into the target, which is asked itself.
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
struct CFk { CFk(); template <typename F2> CFk(DMibKeepsArgument F2 &&_f) : m_p(new auto(_f)) {} CFk([[clang::annotate("malterlib-keeps-copy-of-argument")]] CFk const &); CFk &operator = ([[clang::annotate("malterlib-keeps-copy-of-argument")]] CFk const &); ~CFk(); void *m_p; };
struct CVk { CFk m_f; template <typename F2> void f_Insert(DMibKeepsArgument F2 &&_f) { m_f = CFk(_f); } void f_Run(); }; inline CVk g_Vk; struct CVw { CFk m_f; CVw(); CVw(CVw const &); CVw &operator = (CVw const &); template <typename F2> void f_Insert(DMibKeepsArgument F2 &&_f) { m_f = CFk(_f); } }; struct CVx { CVw m_w; template <typename F2> void f_Insert(DMibKeepsArgument F2 &&_f) { m_w.f_Insert(_f); } };
void a01() { CD L; CVd A; CVd D; D.m_f = CFo(F); A = D; } // W the compiler's, a member's is written and undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CD L; CVd A; CVd &r = A; CVd D; D.f_Insert(F); r = D; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { CD L; CVd D; D.f_Insert(F); CVd A; A = D; } // W a later one
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04() { CD L; CVw A; CVw D; D.f_Insert(F); A = D; } // W written and undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { CD L; CVx A; CVx D; D.f_Insert(F); A = D; } // W a member's of a member
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CD L; CVw A; CVw D; D.f_Insert(F); A.operator = (D); } // W by the function's name
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07() { CD L; CVw A; CVw D; D.f_Insert(F); A = static_cast<CVw &&>(D); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { CD L; CVw A, B; CVw D; D.f_Insert(F); B = A = D; } // W a chain
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b01() { CD L; CVk A; CVk D; D.f_Insert(F); A = D; } // C declared, the member's
void b02() { CD L; CVk A; CVk D; D.f_Insert(F); A = D; g_Vk = A; } // W given out of the copy
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void b03() { CD L; CVw A; CVw D; A = D; D.f_Insert(F); } // W? before it was put in: a written one keeps no order (R127)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b04() { CD L; CVk A; CVk D; A = D; D.f_Insert(F); g_Vk = A; } // W known false on every head: declared, before it was put in
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void b05() { CD L; CVw D; D.f_Insert(F); D = CVw(); } // C assigned to, not from
void b06() { CD L; CVk D; D.f_Insert(F); CVk A(D); } // W known false on every head: a constructor's declared copy
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d01() { CD L; CV A; CV D; D.f_Insert(F); A = D; } // W its assignment is written
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d02() { CD L; CV A; CV &r = A; CV D; D.f_Insert(F); r = D; } // W its assignment is written
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d03() { CD L; CV D; D.f_Insert(F); CV A; A = D; } // W its assignment is written
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e01() { CD L; CVd A; CVd D; D.f_Insert(F); A = D; } // W the compiler's, its member's is written
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e02() { CD L; CVd A; CVd &r = A; CVd D; D.f_Insert(F); r = D; } // W the compiler's, its member's is written
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c01() { CD L; CVw C; auto f = [&] { CVw D; D.f_Insert(F); C = D; }; f(); } // W a closure's own holder, the target outside
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c02() { CD L; CVk C; auto f = [&] { CVk D; D.f_Insert(F); C = D; }; f(); } // C declared
