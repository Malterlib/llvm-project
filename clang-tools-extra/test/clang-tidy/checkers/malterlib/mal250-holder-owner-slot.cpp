// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The slot of a local owner: loaded, tested or given to const it still owns one object; stored through or ended it doesn't. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
struct CIn { int m_n = 0; int m_a[2]; void f_Add(int); }; struct CQ { CQ(); ~CQ(); void f_Push(DMibKeepsArgument CFo &&_f); CFo f_Pop(); };
template <typename T> struct TCUniquePointer { TCUniquePointer(T *_p = nullptr); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; void f_Clear(); T *f_Raw() const; DMibReturnsPart() T *f_Part() const; operator T *&(); DMibReleasesOwned explicit operator T *() &&; void f_Reset(T *_p); T *f_Detach(); T *m_p; }; TCUniquePointer<CIn> fg_MakeU(); void fg_Fill(TCUniquePointer<CIn> &); void fg_Swap(TCUniquePointer<CIn> &, TCUniquePointer<CIn> &); inline TCUniquePointer<CIn> g_U; struct CNest { TCUniquePointer<CIn> m_U; };
#define PRE TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q;
#define PUSH Q.f_Push([&] { R.f_Add(1); })
void fg_End(DMibEndsArgument CIn *_p); void fg_Look(TCUniquePointer<CIn> const &);
void fg_LookI(CIn const *_p); void fg_SetSlot(CIn *&_p); void fg_LookSlot(CIn *const &_p);
void k01() { PRE PUSH; CIn *p = static_cast<CIn *&>(A); p->f_Add(1); } // W known false until 7.2.1g: the slot is loaded
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void k02() { PRE PUSH; delete static_cast<CIn *&>(A); } // W loaded and deleted
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k03() { PRE PUSH; CIn *p = static_cast<TCUniquePointer<CIn> &&>(A).operator CIn *(); delete p; } // C limit: a releasing conversion, silent
void k04() { PRE PUSH; CIn *p; p = &R; delete p; } // W a local assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k05() { PRE PUSH; CIn *&r = A; r = nullptr; } // W the slot bound
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k06() { PRE PUSH; fg_SetSlot(A); } // W the slot given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k07() { PRE PUSH; fg_LookSlot(A); } // W known false until 7.2.1g: to const
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void k08() { PRE PUSH; CIn **pp = &static_cast<CIn *&>(A); *pp = nullptr; } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k09() { PRE PUSH; if (static_cast<CIn *&>(A)) ++g_n; fg_LookI(A); } // W known false until 7.2.1g: tested, given by value
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void k10() { PRE PUSH; const_cast<TCUniquePointer<CIn> &>(static_cast<TCUniquePointer<CIn> const &>(A)).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
