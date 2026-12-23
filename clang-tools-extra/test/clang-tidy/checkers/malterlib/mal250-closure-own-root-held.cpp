// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): what an object that a closure captured holds.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
struct CD { int m_V = 0; }; inline CD const *g_p; inline CD const *g_pc; struct CV { CD const *m_p = nullptr; int m_n = 0; void f_Fill(CD const *_p) { m_p = _p; } void f_FillU(CD const *_p); }; void fg_Fill(CV &_v, CD const *_p); void fg_FillK(CV &_v, DMibKeepsArgument CD const *_p); void fg_FillH(CV &_v, CV const &_h); bool fg_B(); struct CK { CK(DMibKeepsArgument CD const &_d); CD const *m_p; }; struct CTwo { CK m_k; CD const *m_q; };
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void a01() { CD L; CV v; auto s = [&] { fg_Fill(v, &L); }; s(); auto f = [&] { return v.m_p; }; g_p = f(); } // ? a05
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a02() { CD L; CV v; fg_Fill(v, &L); g_p = v.m_p; } // ? its direct form
void a03() { CD L; CV v; auto s = [&] { v.f_Fill(&L); }; s(); auto f = [&] { return v.m_p; }; g_p = f(); } // ? a06
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a04() { CD L; CV v; v.f_Fill(&L); g_p = v.m_p; } // ? its direct form
void a05() { CD L; CV v; fg_Fill(v, &L); auto f = [&] { return v.m_p; }; g_p = f(); } // ? a13
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a06() { CD L; CV v; fg_FillK(v, &L); auto f = [&] { return v.m_p; }; g_p = f(); } // ? declared to keep
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a07() { CD L; CV v; fg_FillK(v, &L); g_p = v.m_p; } // ? the same, direct
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a08() { CD L; CV h; h.m_p = &L; CV v; fg_FillH(v, h); auto f = [&] { return v.m_p; }; g_p = f(); } // ? what the argument holds
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a09() { CD L; CV h; h.m_p = &L; CV v; fg_FillH(v, h); g_p = v.m_p; } // ? the same, direct
void a10() { CD L; CV v; v.m_p = &L; auto f = [&] { return v.m_p; }; g_p = f(); } // ? stored
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CD L; CV v; auto f = [&] { return v.m_p; }; g_p = f(); } // ? nothing stored
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void b01() { CD L; CD const *p = nullptr; ++p; auto l = [&] { return p; }; g_pc = l(); } // ? u1 inc
void b02() { CD L; CD const *p = nullptr; ++p; g_pc = p; } // ? its direct form
void b03() { CD L; CD const *p = nullptr; auto l = [&] { return p; }; g_pc = l(); } // ? without the step
void b04() { CD L; CD const *p = &L; ++p; auto l = [&] { return p; }; g_pc = l(); } // ? of L
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b05() { CD L; CD const *p = nullptr; p = &L; p += 1; auto l = [&] { return p; }; g_pc = l(); } // ? of L
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b06() { CD const *p = nullptr; ++p; auto l = [&] { return p; }; g_pc = l(); } // ? no local at all
void b07() { CD L; CD const *p = nullptr; p += 1; auto l = [p] { return p; }; g_pc = l(); } // ? u1 add
void c01() { CD L; CTwo T{CK(L), 0}; auto l = [T] { return T.m_q; }; g_p = l(); } // ? c2
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c02() { CD L; CTwo T{CK(L), 0}; g_p = T.m_q; } // ? its direct form
void c03() { CD L; CTwo T{CK(L), 0}; auto l = [T] { return T.m_k.m_p; }; g_p = l(); } // ? the kept one
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c04() { CD L; CTwo T{CK(L), 0}; g_p = T.m_k.m_p; } // ? direct
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c05() { CD L; CTwo T{CK(L), 0}; T.m_q = &L; auto l = [T] { return T.m_q; }; g_p = l(); } // ? stored
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
