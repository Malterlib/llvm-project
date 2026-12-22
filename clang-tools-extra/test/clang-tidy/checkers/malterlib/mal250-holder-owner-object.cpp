// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in a later holder refers to of what a local owner owns ends with the owner only while the owner is just accessed:
// any other use may give it another object. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
struct CIn { int m_n = 0; int m_a[2]; void f_Add(int); }; struct CQ { CQ(); ~CQ(); void f_Push(DMibKeepsArgument CFo &&_f); CFo f_Pop(); };
template <typename T> struct TCUniquePointer { TCUniquePointer(T *_p = nullptr); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; void f_Clear(); void f_Reset(T *_p); T *f_Detach(); T *m_p; }; TCUniquePointer<CIn> fg_MakeU(); void fg_Fill(TCUniquePointer<CIn> &); void fg_Swap(TCUniquePointer<CIn> &, TCUniquePointer<CIn> &); inline TCUniquePointer<CIn> g_U; struct CNest { TCUniquePointer<CIn> m_U; };
#define PRE TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q;
#define PUSH Q.f_Push([&] { R.f_Add(1); })
void r01() { PRE PUSH; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void r02() { PRE PUSH; A = fg_MakeU(); } // W given another object
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r03() { PRE PUSH; A.f_Clear(); } // W cleared by its member function
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r04() { PRE PUSH; A.f_Reset(new CIn); } // W reset
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r05() { PRE PUSH; A = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r06() { PRE PUSH; fg_Fill(A); } // W changed by a call
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r07() { PRE PUSH; auto &a = A; a = fg_MakeU(); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r08() { PRE PUSH; [&] { A = fg_MakeU(); }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r09() { PRE PUSH; delete &R; } // W deleted by hand
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r10() { PRE PUSH; { TCUniquePointer<CIn> B; fg_Swap(A, B); } } // W swapped with one that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r11() { PRE PUSH; { TCUniquePointer<CIn> B = static_cast<TCUniquePointer<CIn> &&>(A); } } // C not seen: moved into one that ends first
void r12() { PRE PUSH; A.m_p = nullptr; } // W known false, as before the walk: its pointer is stored: not told
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r13() { PRE PUSH; auto *p = &A; p->f_Clear(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r14() { PRE PUSH; if (g_b) A = fg_MakeU(); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r15() { PRE PUSH; A->m_n = 1; (*A).f_Add(1); if (A.m_p) ++g_n; } // W known false until 7.2.1g: only used
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void r16() { CNest N; auto &R = *N.m_U; CQ Q; PUSH; N.m_U = fg_MakeU(); } // W a member owner
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'N' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r17() { CNest N; auto &R = *N.m_U; CQ Q; PUSH; } // W known false, as before the walk: a member owner
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'N' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r18() { PRE A = fg_MakeU(); PUSH; } // W R is of the first object, which has ended
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r19() { PRE PUSH; delete A.f_Detach(); } // W released and deleted
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
