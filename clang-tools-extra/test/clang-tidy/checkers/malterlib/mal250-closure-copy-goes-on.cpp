// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A view of a part of a closure's own copy that is kept in the same copy is reported where it goes on from there: read out of it,
// copied with it, given back, or where what it is put in reads it at its end after the copy ended. Where an object of the closure is
// given to what can be read after it, whose copy views the first one's, it is reported where it is kept. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-async-destroy.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CElem { CElem *m_pParent = nullptr; int m_n = 0; };
struct CPair { CElem m_A; CElem m_B; CElem *m_pOut = nullptr; void f_Keep(DMibKeepsArgument CElem &_E); };
struct CReads { CElem m_A; CElem m_B; CElem *m_pOut = nullptr; int m_n = 0; ~CReads(); void f_Keep(DMibKeepsArgument CElem &_E); }; // its end reads what it holds
struct CShare { NMib::NStorage::TCSharedPointer<CElem> m_pS; CElem m_E; };
inline CElem *g_pEl; inline CPair g_P; bool fg_B(); struct CNumber { int m_n = 0; }; void fg_UseE(CElem const *_p);
using FFn = NMib::NFunction::TCFunction<void ()>;
CElem *fg_Up(CElem const &_E);
#define L_ [L]() mutable { fg_UseE(L.m_A.m_pParent); L.m_A.m_pParent = &L.m_B; }
void a01() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; g_pEl = L.m_A.m_pParent; }; l(); } // W read out
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a02() { CPair L; auto l = [L]() mutable { g_pEl = L.m_A.m_pParent; L.m_A.m_pParent = &L.m_B; }; l(); l(); } // W by the next run
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a03() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; g_P = L; }; l(); } // W copied with the whole
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a04() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; auto k = L; g_P = k; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a05() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; return L.m_A.m_pParent; }; g_pEl = l(); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a06() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; return L; }; g_P = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a07() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; auto m = [&] { g_P = L; }; m(); }; l(); } // W by a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a08() { CPair L; CPair M; auto l = [L, &M]() mutable { L.m_A.m_pParent = &L.m_B; M = L; }; l(); g_P = M; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a09() { CPair L; CPair M; auto l = [L, M]() mutable { L.m_A.m_pParent = &M.m_B; g_pEl = L.m_A.m_pParent; }; l(); } // W by another copy
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a10() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; throw L; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given {{.*}}
void a12() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; g_pEl = fg_Up(L.m_A); }; l(); } // W by a function that doesn't declare what it gives
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a13() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; __builtin_memcpy(&g_P, &L, sizeof(L)); }; l(); } // W by its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a11() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; fg_UseE(L.m_A.m_pParent); }; l(); } // C (reported: what it is given leads on, so it isn't told that it only looks)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// Given to what doesn't tell what it does with it (R360 (c)): reported where it is put in the copy.
struct CTakes { CElem *m_q; CTakes(CPair &_P); }; struct CTakesC { CElem *m_q; CTakesC(CElem const &_E); };
void fg_Store(CPair &_P); void fg_StoreC(CPair const *_p); void fg_StoreV(CElem _E); void fg_StoreP(CElem *_p); int fg_Look(CNumber const &_N);
void g01() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; CTakes t(L); g_pEl = t.m_q; }; l(); } // W an object made of it
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g02() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; new CTakesC(L.m_A); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g03() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; fg_Store(L); }; l(); } // W nothing is given back
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g04() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; fg_StoreC(&L); }; l(); } // W through const
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g05() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; fg_StoreV(L.m_A); }; l(); } // W a part by value
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g06() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; fg_StoreP(L.m_A.m_pParent); }; l(); } // W the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g07() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; CElem *p = L.m_A.m_pParent; fg_StoreP(p); }; l(); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g08() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; auto k = L; fg_Store(k); }; l(); } // W a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g09() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; auto &r = L; fg_Store(r); }; l(); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g10() { CPair L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; fg_Store(L); }; l(); } // W by the closure's other copy
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g11() { CPair L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; auto m = [L]() mutable { fg_Store(L); }; m(); }; l(); } // W captured by copy again
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void g12() { CPair L; CNumber N; auto l = [L, N]() mutable { L.m_A.m_pParent = &L.m_B; (void)fg_Look(N); }; l(); } // C another copy
// What a class that writes a destructor, or an owner, holds isn't followed: reported where it is put there when it can go on.
void u01() { CReads L; auto l = [L]() mutable { L.m_A.m_pParent = &L.m_B; g_pEl = L.m_A.m_pParent; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void u02() { CReads L; auto l = [L]() mutable { g_pEl = L.m_pOut; L.m_pOut = &L.m_B; }; l(); l(); } // W by the next run
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void u03(NMib::NStorage::TCSharedPointer<CPair> _p) { auto l = [_p]() mutable { _p->m_A.m_pParent = &_p->m_B; g_pEl = _p->m_A.m_pParent; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: the closure's own copy of '_p' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void u04() { CReads L; CReads M; auto l = [L, M]() mutable { L.m_A.m_pParent = &L.m_B; M.m_n = L.m_n; }; l(); } // C a number read beside it
// Read by the end of what it is put in, after the copy ended.
void b01() { CReads L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b02() { CReads L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &M.m_B; CElem *p = M.m_A.m_pParent; L.m_B.m_pParent = p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:133: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b03() { CReads L; CPair M; auto l = [&L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; }; l(); } // W a local declared before the closure
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:106: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b04() { CReads L; CPair M; auto l = [L, M]() mutable { L.m_A.m_pParent = M.m_A.m_pParent; M.m_A.m_pParent = &M.m_B; }; l(); l(); } // W by the next run
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b05() { CPair L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; }; l(); } // C its end reads nothing
void b06() { CReads L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &L.m_B; L.m_pOut = M.m_A.m_pParent; }; l(); } // C a part of itself, by the other one
void b07() { CPair L; CPair M; auto l = [&L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; }; l(); } // C (reported where it is put: the outer local can be given on)
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void b08() { CReads L; CPair M; auto l = [L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; L.m_A.m_pParent = nullptr; }; l(); } // C taken out again before
void b09() { CReads L; CPair M; auto l = [&L, M]() mutable { M.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = M.m_A.m_pParent; }; l(); L.m_A.m_pParent = nullptr; } // C (as b07)
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void b10() { CReads L; CPair M; auto l = [L, M]() mutable { M.m_pOut = &M.m_B; auto m = [&] { L.m_A.m_pParent = &M.m_B; }; m(); }; l(); } // W put there by a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:113: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b11() { CReads L; CPair M; auto l = [L, M]() mutable { auto m = [&] { auto k = [&] { L.m_A.m_pParent = &M.m_B; }; k(); }; m(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b12() { CReads L; CPair M; auto l = [&L, M]() mutable { auto m = [&] { L.m_A.m_pParent = &M.m_B; }; m(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: the closure's own copy of 'M' ends with the closure, but what refers to it is kept here in 'L'; keep it {{.*}}
void b13() { CPair L; CPair M; auto l = [L, M]() mutable { auto m = [&] { L.m_A.m_pParent = &M.m_B; }; m(); }; l(); } // C its end reads nothing
void b14() { CReads L; CPair M; auto l = [L, M]() mutable { auto m = [&] { L.m_A.m_pParent = &M.m_B; L.m_A.m_pParent = nullptr; }; m(); }; l(); } // C
// An object of the closure that is made of another one.
void k01() { CPair L; FFn f; { auto l = L_; l(); f = l; } f(); } // W a copy that is called when the first one ended
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k02() { CPair L; FFn f; { FFn h = L_; h(); f = h; } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k03() { CPair L; FFn f; { auto l = L_; l(); f = [l]() mutable { l(); }; } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k04() { CPair L; FFn f; { auto l = L_; auto m = [l]() mutable { l(); }; m(); f = m; } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k05() { CPair L; auto f = [&] { auto l = L_; l(); return l; }; auto k = f(); k(); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what refers to it is kept here in 'k', which is{{.*}}
void k06() { CPair L; FFn f; for (int i = 0; i < 2; ++i) { auto l = L_; if (i) f(); l(); f = FFn(l); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k07() { CPair L; auto l = L_; l(); auto k = l; k(); } // C the copy ends first
void k08() { CPair L; auto l = L_; l(); auto m = [l]() mutable { l(); }; m(); } // C (as a11)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k09() { CPair L; auto l = L_; auto m = [&] { l(); }; m(); m(); } // C (as a11)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k10(CPair *_p) { CPair L; auto l = [L, _p]() mutable { _p->m_A.m_pParent = &L.m_B; }; l(); auto k = l; k(); } // known miss: a closure that is copied afterwards isn't in place, and nothing that it keeps of its own copies is judged
void k11(CPair *_p) { CPair L; auto l = [L, _p]() mutable { _p->m_A.m_pParent = &L.m_B; auto m = [L]() mutable { L.m_A.m_pParent = &L.m_B; }; m(); }; l(); auto k = l; k(); } // W nor is what a closure in such a one keeps told: the view is reported where it is put in the copy
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void k12() { CPair L; auto l = [L]() mutable { g_pEl = &L.m_B; }; l(); auto k = l; } // known miss: the same
