// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in a later local holder captures of what an earlier local owner owns ends with that owner (7.5.2), while the
// owner keeps it. W: reported, C: clean.
#include "malterlib-actor-phase.h"
template <typename T> struct TCUniquePointer { TCUniquePointer(T *_p = nullptr); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; T *m_p; }; namespace NMib { template <typename T> constexpr T &&fg_Move(T &_o) noexcept { return static_cast<T &&>(_o); } } using NMib::fg_Move;
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; explicit operator bool () const; void *m_p; };
struct CQ { CQ(); ~CQ(); void f_Push(DMibKeepsArgument CFo &&_f); CFo f_Pop(); }; struct CIn { int m_n = 0; int m_a[2]; void f_Add(int); DMibReturnsPart() int &f_N(); int &f_U(); };
extern bool g_b; TCUniquePointer<CIn> fg_MakeU(); TCUniquePointer<int> fg_MakeI(); inline TCUniquePointer<CIn> g_U;
#define DRAIN while (auto f = Q.f_Pop()) f()
void q6() { TCUniquePointer<int> A = fg_MakeI(); auto &R = *A; CQ Q; Q.f_Push([&] { ++R; }); DRAIN; } // W known false until 7.2.1g: what a unique pointer owns
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void q2() { TCUniquePointer<int> A = fg_MakeI(); auto &R = *A; CQ Q; Q.f_Push([&] { ++R; }); } // W known false until 7.2.1g: never popped
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void q3() { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q; for (int i = 0; i < 3; ++i) { Q.f_Push([&] { R.f_Add(1); }); DRAIN; } } // W known false until 7.2.1g: in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void q5() { [&] { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q; Q.f_Push([&] { R.f_Add(1); }); DRAIN; }(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out): in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void r1() { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = A->m_n; CQ Q; Q.f_Push([&] { ++R; }); } // W known false until 7.2.1g: a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void r2() { TCUniquePointer<CIn> A = fg_MakeU(); auto *p = &*A; CQ Q; Q.f_Push([p] { p->f_Add(1); }); } // W known false until 7.2.1g: a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void r3() { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = A->f_N(); CQ Q; Q.f_Push([&] { ++R; }); } // W known false until 7.2.1g: a declared part of it
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
void r4() { TCUniquePointer<CIn> A = fg_MakeU(); CQ Q; Q.f_Push([&r = *A] { r.f_Add(1); }); } // W known false until 7.2.1g: an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CQ Q; TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; Q.f_Push([&] { R.f_Add(1); }); } // W the owner ends first
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CQ Q; { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; Q.f_Push([&] { R.f_Add(1); }); } DRAIN; } // W the owner's scope is within
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'A' ends with its scope, but what refers to it is kept here in 'Q', which is declared in a scope enclosing 'A''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w3() { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q; Q.f_Push([&] { R.f_Add(1); }); A = fg_MakeU(); DRAIN; } // W replaced
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { TCUniquePointer<CIn> A = fg_MakeU(); auto &R = *A; CQ Q; Q.f_Push([&] { R.f_Add(1); }); g_U = fg_Move(A); DRAIN; } // C moved on: a global owns it, longer
struct CVU { ~CVU(); CFo &f_Insert(CFo &&_f); CFo m_f; };
