// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Another object of the holder's class that is given what it holds is followed; visitors of every kind; the order before the insert
// is kept only for a recognised swap (fg_Swap2, listed in SwapFunctions here); its address put into any part of another object. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CVW : CV { void f_CopyTo(CV &_o) const; void f_CopyToP(CV *_o) const; void f_CopyC(CV const &_o); void f_CopyV(CV _o); void f_Both(CV &_a, CV &_b) const; }; struct CVis { void f_On(CFo &_f) { g_f = _f; } }; struct CVisI { virtual void f_On(CFo &_f) = 0; }; struct CVisD : CVisI { void f_On(CFo &_f) override { g_f = _f; } }; struct CHasVis { CVis m_v; int m_n; }; struct CRefVis { CVis *m_p; }; struct CTplVis { template <typename T> void f_On(T &_f) { g_f = _f; } }; struct CDerVis : CVis {}; struct CNodeV { CFo m_f; CNodeV *m_pParent = nullptr; void f_Insert(DMibKeepsArgument CFo &&_f); ~CNodeV(); }; inline CNodeV g_Root; void fg_Link(CNodeV &_c, CNodeV &_p); void fg_Merge(CV &_a, CV &_b); void fg_LinkP(CNodeV *_c, CNodeV *_p); void fg_Swap(CNodeV &, CNodeV &);
struct CA2 : CV { void f_1(CVisI &_v); void f_2(CHasVis &_v); void f_3(CRefVis _v); void f_4(CTplVis &_v); void f_5(CDerVis const &_v); void f_6(CVis *_p); void f_7(CVis &&_v); void f_8(CVW &_v); };
struct CPlainP { CV *m_p = nullptr; }; struct COut { CPlainP m_i; CPlainP &f_In(); ~COut() { g_V = *m_i.m_p; } }; struct CRefG { CPlainP &m_r; ~CRefG() { g_V = *m_r.m_p; } };
#define INW CVW C; C.f_Insert(F)
#define INA CA2 C; C.f_Insert(F)
// The holder's own class is exempt: what it is copied into is followed.
void a01() { CD L; INW; CV D; C.f_CopyTo(D); g_V = D; } // W D leaves
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a02() { CD L; INW; CV D; C.f_CopyTo(D); g_f = D.m_f; } // W a part of D leaves
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CV a03() { CD L; INW; CV D; C.f_CopyTo(D); return D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a04() { CD L; INW; CV D; C.f_CopyToP(&D); g_V = D; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a05() { CV D; CD L; INW; C.f_CopyTo(D); } // W D ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a06() { CD L; INW; CV D, E; C.f_CopyTo(D); fg_Swap2(D, E); g_V = E; } // W on through a swap
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a07() { CD L; INW; CV D; auto &r = D; C.f_CopyTo(r); g_V = D; } // W a name of D
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a08() { CD L; INW; CV D; C.f_Both(D, g_V); } // W beside a global
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a09() { CD L; INW; CV D; C.f_CopyTo(D); auto l = [&] { g_V = D; }; l(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a10() { CD L; INW; CV D; C.f_CopyTo(D); D.f_Run(); } // W the other local gets its address
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a11() { CD L; INW; CV D; for (int i = 0; i < 2; ++i) { g_V = D; C.f_CopyTo(D); } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a12() { CD L; INW; CV D; C.f_CopyTo(D); throw D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a13(CV &_o) { CD L; INW; C.f_CopyTo(_o); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a14() { CD L; INW; C.f_CopyC(g_V); } // W known false until 7.2.1g: another object to const
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// Visitors.
void v01() { CD L; INA; CVisD V; C.f_1(V); } // W by an interface
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v02() { CD L; INA; CHasVis V; C.f_2(V); } // W a member is the visitor
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v03() { CD L; INA; CVis V; C.f_3(CRefVis{&V}); } // W a class that points to one
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v04() { CD L; INA; CTplVis V; C.f_4(V); } // W a template member
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v05() { CD L; INA; CDerVis V; C.f_5(V); } // W a base's
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v06() { CD L; INA; CVis V; C.f_6(&V); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void v07() { CD L; INA; C.f_7(CVis()); } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The order of a free function.
void o01() { CD L; CV C; fg_Merge(C, g_V); INS; } // W two of one type, one a global registry
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o02() { CD L; CNodeV C; fg_Link(C, g_Root); INS; } // W the class can hold the address
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o03() { CD L; CNodeV C; fg_LinkP(&C, &g_Root); INS; } // W by pointers
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o04() { CD L; CNodeV C; CNodeV P; fg_Link(C, P); INS; } // W a local parent whose destructor can use it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void o05() { CD L; CNodeV C; fg_Swap(C, g_Root); INS; } // W known false until 7.2.1g: a swap by its name
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o06() { CD L; CV C; fg_Swap2(C, g_V); INS; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// The address in a part.
void h01() { CD L; CV C; COut o; CPlainP *p = &o.m_i; p->m_p = &C; INS; } // W by a pointer to the part
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h02() { CD L; CV C; COut o; o.f_In().m_p = &C; INS; } // W by a call's result
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h03() { CD L; CV C; CPlainP i; CRefG g{i}; i.m_p = &C; INS; } // W another object refers to the part
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h04() { CD L; CV C; COut o; o.m_i = CPlainP{&C}; INS; } // W assigned as a whole
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h05() { CD L; CV C; CPlainP i{&C}; COut o; o.m_i = i; INS; } // W through a plain one
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
