// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A holder's address put into another object before it is given anything, by every way and into every part of it; and a visitor
// that is given what it holds. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CReg { CV *m_p = nullptr; ~CReg(); void f_Add(CV &_v); }; inline CReg g_Reg; void fg_Register(CV &_v, CReg &_r); void fg_RegisterG(CV &_v); void fg_Other(CV &_v, int &_n);
struct CAggP { CV *m_p = nullptr; ~CAggP() { if (m_p) g_V = *m_p; } }; struct CPlainP { CV *m_p = nullptr; }; struct COut { CPlainP m_i; CV *m_a[2] = {}; ~COut() { g_V = *m_i.m_p; } };
struct SV { void operator () (CFo &_f) const { g_f = _f; } }; struct CVis { void f_On(CFo &_f) { g_f = _f; } }; struct CV3 : CV { void f_Accept(CVis &_v) { _v.f_On(m_f); } void f_AcceptC(CVis const &_v); };
// The order of a use before the insert.
void o01() { CD L; CV C; fg_Register(C, g_Reg); INS; } // W a free function can register it
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o02() { CD L; CV C; g_Reg.f_Add(C); INS; } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o03() { CD L; CV C; CReg R; fg_Register(C, R); INS; } // W into a local that uses it at its end
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o04() { CD L; CV C; fg_Swap2(C, g_V); INS; } // W known false until 7.2.1g: a swap is over
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o05() { CD L; CV C; fg_Other(C, g_n); INS; } // W undeclared: it can keep the address and use it later
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// Attached by other ways.
void h01() { CD L; CV C; CPlainP r{&C}; INS; g_V = *r.m_p; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h02() { CD L; CV C; CPlainP r{&C}; INS; r.m_p->f_Run(); } // W known false until 7.2.1g: only run
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void h03() { CD L; CV C; COut o; o.m_i.m_p = &C; INS; } // W the outer class uses it
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h04() { CD L; CV C; COut o; o.m_a[0] = &C; INS; } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h05() { CD L; CV C; CAggP g; auto &r = g.m_p; r = &C; INS; } // W by a reference to the member
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h06() { CD L; CV C; CAggP a[1] = {{&C}}; INS; } // W an array of guards
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h07() { CD L; CV C; auto p = new CAggP{&C}; INS; delete p; } // W a new guard
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h08() { CD L; CV C; CAggP g; CV *q = &C; g.m_p = q; INS; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h09() { CD L; CV C; COut o{{&C}}; INS; } // W nested braces
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// A visitor.
void v01() { CD L; CV C; INS; C.f_ForEach(SV{}); } // W a functor that stores it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v02() { CD L; CV3 C; INS; CVis V; C.f_Accept(V); } // W a visitor object
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v03() { CD L; CV C; INS; SV s; C.f_ForEach(s); } // W a local functor
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v04() { CD L; CV C; INS; auto l = [](CFo &f) { g_f = f; }; C.f_ForEach(l); } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v05() { CD L; CV C; INS; C.f_ForEach([](auto &f) { g_f = f; }); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v06() { CD L; CV C; CV E; INS; C.f_ForEach([&](CFo &f) { E.m_f = f; }); E.f_Run(); } // W known false, as before the walk: into a local that stays
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'E' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v07() { CD L; CV C; CV E; INS; C.f_ForEach([&](CFo &f) { E.m_f = f; }); g_V = E; } // W which leaves
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'E' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v08() { CD L; CV3 C; INS; CVis V; C.f_AcceptC(V); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
