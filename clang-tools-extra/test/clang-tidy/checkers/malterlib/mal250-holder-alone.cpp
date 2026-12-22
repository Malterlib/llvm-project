// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// How a local holder is made, assigned to and given what it keeps: only what is on the list keeps it local. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CNd; struct CReg { CNd *m_p = nullptr; ~CReg(); void f_Add(CNd &_n); void f_AddC(CNd const &_n); }; inline CReg g_Reg; struct CLink { CLink *m_pNext = nullptr; }; struct CLList { CLink *m_pFirst = nullptr; ~CLList(); void f_Insert(CLink &_l); void f_InsertP(CLink *_p); }; inline CLList g_List; inline CLink *g_pLink; inline int *g_pN;
struct CNd { CFo m_f; CNd *m_pParent = nullptr; CLink m_Link; int m_n = 0; CNd(); explicit CNd(CNd *_pParent); CNd(CNd const &); ~CNd(); CNd &operator = (CNd const &); CNd &operator = (CReg &_r); CNd &operator += (CReg &_r); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CLink &f_Link(); int &f_N(); }; inline CNd g_Root; CNd fg_MakeNd(CNd &_Parent); CNd fg_MakeNdC(int _n); void fg_Leak(CNd &_n); struct CWNd { CNd m_C; CWNd(CNd &_Parent); CWNd(); };
struct CAg { CNd m_C; CNd *m_pParent = nullptr; }; struct CKG { CV const &m_r; CKG(DMibKeepsArgument CV const &_r); ~CKG(); }; struct CKGP { CV const *m_p; CKGP(DMibKeepsArgument CV const *_p); ~CKGP(); };
struct CCb { CFo m_f; CFo m_cb; void f_Insert(DMibKeepsArgument CFo &&_f); void f_SetCb(DMibKeepsArgument TCFunction<void (CFo &)> &&_f); void f_Run(); ~CCb(); };
#define IND C.f_Insert(F)
// 1 how the holder is made (madeAlone)
void m01() { CD L; CNd C(&g_Root); IND; } // W its constructor (the pinned form)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m02() { CD L; CNd C = g_b ? CNd(&g_Root) : CNd(); IND; } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m03() { CD L; CNd C = fg_MakeNd(g_Root); IND; } // W a function's result, made in place
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m04() { CD L; CNd a[2] = {CNd(&g_Root), CNd()}; a[0].f_Insert(F); } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m05() { CD L; CAg A{CNd(&g_Root)}; A.m_C.f_Insert(F); } // W a member of an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m06() { CD L; CWNd W(g_Root); W.m_C.f_Insert(F); } // W a class that holds it
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m07() { CD L; CNd C = CNd(&g_Root); IND; } // W a temporary made in place
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m08() { CD L; CNd C = ({ CNd{&g_Root}; }); IND; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m09() { CD L; CNd C = (g_n++, CNd(&g_Root)); IND; } // W a comma
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m10() { CD L; auto &&C = CNd(&g_Root); C.f_Insert(F); } // W an extended temporary
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m11() { CD L; CNd C = fg_MakeNdC(1); IND; } // W the result of a call isn't on the list
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void m12() { CD L; CNd C{}; IND; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// 2 assigned to (an early "stays" for the left side)
void a01() { CD L; CNd C; C = g_Reg; IND; } // W an assignment that is given a registry
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a02() { CD L; CNd C; C += g_Reg; IND; } // W the same as another operator
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a03() { CD L; CNd C; fg_Leak(C = CNd()); IND; } // W the assignment's result given on
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a04() { CD L; CNd C; g_pV = nullptr; g_Reg.f_Add(C = CNd()); IND; } // W the same into a registry
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a05() { CD L; CV C; INS; g_V = (C = C); } // W its result copied out after
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a06() { CD L; CV C; g_pV = &(C = CV()); INS; } // W its address by the result
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a07() { CD L; CNd C; C = CNd(); IND; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// 3 a part whose type can hold nothing
void l01() { CD L; CNd C; IND; g_List.f_Insert(C.m_Link); } // W an intrusive link, given after
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void l02() { CD L; CNd C; g_List.f_Insert(C.m_Link); IND; } // W before
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void l03() { CD L; CNd C; g_pLink = &C.m_Link; IND; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void l04() { CD L; CNd C; g_List.f_InsertP(&C.f_Link()); IND; } // W by its getter
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void l05() { CD L; CNd C; g_pLink = &C.f_Link(); IND; } // W stored by its getter
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void l06() { CD L; CNd C; g_n = C.m_n; IND; g_n = C.f_N(); } // W known false until 7.2.1g: numbers read
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// 4 constructors declared to keep it
void k01() { CD L; CV C; CKG g(C); INS; } // W known false until 7.2.1g: declared, kept by a local that ends first (R121)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k02() { CD L; CV C; CKGP g(&C); INS; } // W a pointer, declared
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void k03() { CD L; CV C; INS; CKG g(C); } // W known false until 7.2.1g: declared, kept by a local that ends first (R121)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// 5 what the holder itself keeps is given the content
void c01() { CD L; CCb C; C.f_SetCb([](CFo &f) { g_f = f; }); IND; C.f_Run(); } // W its callback stores it
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c02() { CD L; CCb C; C.f_SetCb([](CFo &f) { f(); }); IND; C.f_Run(); } // W known false until 7.2.1g: only runs it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// 6 a pointer captured by copy in a closure that leaves
void p01() { CD L; CV C; CV *p = &C; g_f = [p] { p->f_Run(); }; INS; } // W C's address leaves
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:65: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p02() { struct CPl { CV *m_p; }; CD L; CV C; CPl i{&C}; g_f = [i] { i.m_p->f_Run(); }; INS; } // W in a plain object
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:93: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p03() { CD L; CV C; g_f = [&C] { C.f_Run(); }; INS; } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
