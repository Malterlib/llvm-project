// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a local owner reaches by accessors declared DMibReturnsReachable() lives as long as the owner keeps its object: the owner
// neither changed nor copied, and nothing changeable called on what is passed through. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CFo { template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(CFo const &); CFo(CFo &&); void operator()() const; void *m_p; };
struct CQue { ~CQue(); void f_Push(DMibKeepsArgument CFo &&_f); bool f_Pop(); };
struct CObj { void f_Add(int); int m_n; };
template <typename T> struct THold0 { ~THold0(); T &f_Access(); void f_End(); int f_Look() const; T *m_p; };
template <typename T> struct THold1 { ~THold1(); DMibReturnsReachable() T &f_Access(); void f_End(); int f_Look() const; T *m_p; };
template <typename H> struct TAct0 { TAct0(int); TAct0(TAct0 const &); ~TAct0(); TAct0 &operator=(TAct0 const &); H *operator->() const; H *m_p; };
template <typename H> struct TAct1 { TAct1(int); TAct1(TAct1 const &); ~TAct1(); TAct1 &operator=(TAct1 const &); DMibReturnsReachable() H *operator->() const; H *m_p; };
#define PUSH Q.f_Push([&] { R.f_Add(1); })
using A00 = TAct0<THold0<CObj>>; using A01 = TAct0<THold1<CObj>>; using A10 = TAct1<THold0<CObj>>; using A11 = TAct1<THold1<CObj>>;
void b00() { A00 A(1); auto &R = A->f_Access(); CQue Q; PUSH; } // W nothing declared
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b01() { A01 A(1); auto &R = A->f_Access(); CQue Q; PUSH; } // W only the accessor
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void b10() { A10 A(1); auto &R = A->f_Access(); CQue Q; PUSH; } // W only the arrow
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void b11() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; } // W known false until 7.2.1g: both
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
void b12() { A11 A(1); auto &R = A->f_Access(); CQue Q; for (int i = 0; i < 3; ++i) { PUSH; while (Q.f_Pop()); } } // W known false until 7.2.1g: in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
void b13() { [&] { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; }(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out): in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
void b14() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; (void)A->f_Look(); } // W known false until 7.2.1g: only looked at
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
void b15() { A11 A(1); CQue Q; Q.f_Push([&] { A->f_Access().f_Add(1); }); } // W known false until 7.2.1g: the owner itself
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'A' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CQue Q; A11 A(1); auto &R = A->f_Access(); PUSH; } // W ends before the queue
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w2() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; A = A11(2); } // W given another
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w3() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; A->f_End(); } // W ended through the holder
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w4() { A11 A(1); auto &H = *A.operator->(); auto &R = H.f_Access(); CQue Q; PUSH; H.f_End(); } // W the same by a name
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w5() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; delete &R; } // W deleted
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w6(A11 &_a) { CQue Q; { A11 A(_a); auto &R = A->f_Access(); PUSH; } } // W inner block
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'A' ends with its scope, but what refers to it is kept here in 'Q', which is declared in a scope enclosing 'A''s and can {{.*}}
void w7() { CQue Q; { auto &R = A11(1)->f_Access(); PUSH; } } // W a view of what a temporary reached
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'R'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored{{.*}}
void w8() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; A11 B = A; B->f_End(); } // W ended by a copy of the owner
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void fg_Any(THold1<CObj> *_p); void fg_AnyC(THold1<CObj> const &_p);
void w9() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; fg_Any(A.operator->()); } // W given to what isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w10() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; [&] { A->f_End(); }(); } // W ended in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w11() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; auto p = A.operator->(); p->f_End(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w12() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; (*A.operator->()).f_End(); } // W by the object
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w13() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; auto &B = A; B->f_End(); } // W by another name of the owner
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w14() { A11 A(1); auto &R = A->f_Access(); CQue Q; PUSH; static_cast<void (*)(THold1<CObj> *)>(fg_Any)(&*A.operator->()); } // W by a pointer to a function
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void b16() { A11 A(1); auto &H = *A.operator->(); auto &R = H.f_Access(); CQue Q; PUSH; if (H.f_Look()) (void)H.f_Look(); } // W known false until 7.2.1g: by a name of the holder
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'A' ends with its scope, but what a call gives back of it by{{.*}}
