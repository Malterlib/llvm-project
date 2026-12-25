// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A closure's own copy of what it captures ends with the closure, and so does what is kept in the same copy: a view of one part
// of it in another part is kept nowhere beyond it (7.5.1). In another copy of the same closure too, unless the end of that one
// reads it: the order the copies end in isn't specified (R201 (c)). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-async-destroy.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CElem { CElem *m_pParent = nullptr; int m_n = 0; };
struct CPair { CElem m_A; CElem m_B; CElem *m_pOut = nullptr; void f_Keep(DMibKeepsArgument CElem &_E); };
struct CReads { CElem m_A; CElem m_B; CElem *m_pOut = nullptr; ~CReads(); void f_Keep(DMibKeepsArgument CElem &_E); }; // its end reads what it holds
struct CShare { NMib::NStorage::TCSharedPointer<CElem> m_pS; CElem m_E; };
inline CElem *g_pEl; inline CPair g_P; bool fg_B(); void fg_UseE(CElem const *_p);
template <typename tf_F> void fg_Now(DMibRunsGivenFunctionInPlace tf_F &&_f) { _f(); }
using FFn = NMib::NFunction::TCFunction<void ()>;
void c01() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; l(); } // C
void c02() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_A; }; l(); l(); } // C to itself
void c03(CPair &_P) { auto l = [C = _P]() mutable { C.m_A.m_pParent = &C.m_B; }; l(); } // C an init capture
void c04() { CPair L; auto l = [L]() mutable { CElem *p = nullptr; for (int i = 0; i < 2; ++i) { auto &G = i ? L.m_A : L.m_B; G.m_pParent = p; p = &G; } }; l(); } // C by a local of the body (reported: another name of the copy)
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void c05() { CPair L; auto l = [L]() mutable { L.f_Keep(L.m_A); }; l(); } // C kept by the copy itself
void c06() { CReads L; auto l = [L]() mutable { L.m_pOut = &L.m_B; L.f_Keep(L.m_A); }; l(); } // C its own end reads a part that is still there (known: the first is reported, since the whole, of a class that writes a destructor, is given to a call)
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void c14() { CReads L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; l(); } // C
void c07(NMib::NStorage::TCSharedPointer<CPair> _p) { auto l = [_p]() mutable { _p->m_A.m_pParent = &_p->m_B; }; l(); } // C both in what is shared
void c08() { CPair L; auto l = [L]() mutable { auto m = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; m(); }; l(); } // C the inner one's own
void c09() { CPair L; auto l = [L]() mutable { auto m = [&] { L.m_A.m_pParent = &L.m_B; }; m(); }; l(); } // C by a closure in it
void c10() { CPair L; [L]() mutable { L.m_A.m_pParent = &L.m_B; }(); } // C called where it is written
void c11() { CPair L; fg_Now([L]() mutable { L.m_A.m_pParent = &L.m_B; }); } // C run in place
void c12() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; fg_Now(l); } // C
void c13() { CPair L; FFn f = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; f(); } // C held by a function object that is only called
void w01() { CPair L; auto l = [L]() mutable { g_pEl = &L.m_B; }; l(); } // W kept elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w02() { CPair L; CElem *p = nullptr; { auto l = [L, &p]() mutable { p = &L.m_B; }; l(); } fg_UseE(p); } // W outside the closure
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here in 'p'; keep it {{.*}}
void w03(CPair *_p) { CPair L; auto l = [L, _p]() mutable { _p->m_A.m_pParent = &L.m_B; }; l(); } // W in what a copied pointer points to
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w04() { CPair L; auto l = [L]() mutable { L.m_pOut->m_pParent = &L.m_B; }; l(); } // W in what a pointer in the copy points to
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w05() { CPair L; auto l = [L]() mutable { CElem K; L.m_A.m_pParent = &K; }; l(); } // W a local of the body in the copy, which is there the next time
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'K' ends with its scope, but what refers to it is kept here in 'L', which is{{.*}}
void w06(CPair *_p) { CPair L; auto l = [L, _p]() mutable { _p->f_Keep(L.m_A); }; l(); } // W kept by what a copied pointer points to
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what refers to it is kept here in '_p', which i{{.*}}
void w07() { CShare L; auto l = [L]() mutable { L.m_pS->m_pParent = &L.m_E; }; l(); } // W what a share in the copy owns lives on
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w08() { CPair L; auto l = [L]() mutable { (fg_B() ? L.m_A : *g_pEl).m_pParent = &L.m_B; }; l(); } // W on one way beyond
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w09() { CPair L; auto l = [L]() mutable { static CPair s; s.m_A.m_pParent = &L.m_B; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void w10() { CPair L; auto l = [L]() mutable { auto m = [&L, Q = L]() mutable { L.m_A.m_pParent = &Q.m_B; }; m(); }; l(); } // W the inner copy ends first
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: the closure's own copy of 'Q' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
struct CT { CElem m_A; CElem m_B; void f() { auto l = [*this]() mutable { m_A.m_pParent = &m_B; }; l(); } }; // C a copy of the object
struct CU { CElem m_A; CElem m_B; void f() { auto l = [*this]() mutable { g_pEl = &m_B; }; l(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can {{.*}}
struct CV { CElem m_A; CElem m_B; void f() { auto l = [*this, pT = this]() mutable { pT->m_A.m_pParent = &m_B; }; l(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can {{.*}}
// Another copy of the same closure.
void s01() { CPair L; CPair M; auto l = [L, M]() mutable { L.m_A.m_pParent = &M.m_B; }; l(); } // C its end reads nothing
void s02() { CPair L; CPair M; auto l = [M, L]() mutable { L.m_A.m_pParent = &M.m_B; }; l(); } // C
void s03() { CPair L; CPair M; fg_Now([L, M]() mutable { L.m_A.m_pParent = &M.m_B; }); } // C
void s04() { CPair L; CPair M; auto l = [L, M]() mutable { L.f_Keep(M.m_B); }; l(); } // C
void s05() { CReads L; CPair M; auto l = [L, M]() mutable { L.m_A.m_pParent = &M.m_B; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '' ends before '' when their object is destroyed, since it is made after it, but what refers to it is kept here in '', whose des{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void s06() { CReads L; CPair M; auto l = [M, L]() mutable { L.m_A.m_pParent = &M.m_B; }; l(); } // W the order isn't specified
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void s07() { CReads L; CPair M; auto l = [L, M]() mutable { L.f_Keep(M.m_B); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '' ends before '' when their object is destroyed, since it is made after it, but what refers to it is kept here in '', whose des{{.*}}
void s08() { CPair L; CReads M; auto l = [L, M]() mutable { L.m_A.m_pParent = &M.m_B; }; l(); } // C only the viewed one's end reads
