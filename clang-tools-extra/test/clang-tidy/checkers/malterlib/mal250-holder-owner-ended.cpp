// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local owner owns one object only while it is just accessed: what it owns ended by hand, its slot stored through, const taken
// away: what a closure in a later holder refers to can be gone. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
struct CIn { int m_n = 0; int m_a[2]; void f_Add(int); }; struct CQ { CQ(); ~CQ(); void f_Push(DMibKeepsArgument CFo &&_f); CFo f_Pop(); };
template <typename T> struct TCUniquePointer { TCUniquePointer(T *_p = nullptr); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; void f_Clear(); T *f_Raw() const; DMibReturnsPart() T *f_Part() const; operator T *&(); void f_Reset(T *_p); T *f_Detach(); T *m_p; }; TCUniquePointer<CIn> fg_MakeU(); void fg_Fill(TCUniquePointer<CIn> &); void fg_Swap(TCUniquePointer<CIn> &, TCUniquePointer<CIn> &); inline TCUniquePointer<CIn> g_U; struct CNest { TCUniquePointer<CIn> m_U; };
#define PRE TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q;
#define PUSH Q.f_Push([&] { R.f_Add(1); })
void fg_End(DMibEndsArgument CIn *_p); void fg_Look(TCUniquePointer<CIn> const &);
void n01() { PRE PUSH; delete A.m_p; } // W by its member
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n02() { PRE PUSH; delete A.f_Raw(); } // W by an undeclared getter
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n03() { PRE PUSH; delete A.f_Part(); } // W by a declared one
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void n04() { PRE PUSH; fg_End(&*A); } // W declared to end it
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n05() { PRE PUSH; fg_End(&R); } // W the same by the reference
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n06() { PRE PUSH; (*A).~CIn(); } // W its destructor
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n07() { PRE PUSH; static_cast<CIn *&>(A) = nullptr; } // W a conversion to the slot
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n08() { PRE PUSH; auto *p = &R; delete p; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n09() { PRE PUSH; [&](auto &a) { a = fg_MakeU(); }(A); } // W a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n10() { PRE PUSH; [&a = A] { a = fg_MakeU(); }(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n11() { PRE PUSH; [&] { delete &R; }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n12() { PRE PUSH; if (A) fg_Look(A); (void)A->m_n; (void)A.f_Raw(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void n13() { PRE PUSH; const auto &a = A; a->f_Add(1); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void n14() { PRE PUSH; const_cast<TCUniquePointer<CIn> &>(static_cast<TCUniquePointer<CIn> const &>(A)) = fg_MakeU(); } // W const taken away
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
