// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A holder given by reference to a parameter declared DMibKeepsArgument, of a local object's constructor or of a member function
// called on one, is kept by that local until it ends (R121). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); template <typename F2> CFo &operator = (DMibKeepsArgument F2 &&_f) { return *this; } ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CNd; struct CReg { CNd *m_p = nullptr; ~CReg(); void f_Add(CNd &_n); void f_AddC(CNd const &_n); }; inline CReg g_Reg; struct CLink { CLink *m_pNext = nullptr; }; struct CLList { CLink *m_pFirst = nullptr; ~CLList(); void f_Insert(CLink &_l); void f_InsertP(CLink *_p); }; inline CLList g_List; inline CLink *g_pLink; inline int *g_pN;
struct CNd { CFo m_f; CNd *m_pParent = nullptr; CLink m_Link; int m_n = 0; CNd(); explicit CNd(CNd *_pParent); CNd(CNd const &); ~CNd(); CNd &operator = (CNd const &); CNd &operator = (CReg &_r); CNd &operator += (CReg &_r); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CLink &f_Link(); int &f_N(); }; inline CNd g_Root; CNd fg_MakeNd(CNd &_Parent); CNd fg_MakeNdC(int _n); void fg_Leak(CNd &_n); struct CWNd { CNd m_C; CWNd(CNd &_Parent); CWNd(); };
struct CAg { CNd m_C; CNd *m_pParent = nullptr; }; struct CKG { CV const &m_r; CKG(DMibKeepsArgument CV const &_r); ~CKG(); }; struct CKGP { CV const *m_p; CKGP(DMibKeepsArgument CV const *_p); ~CKGP(); };
struct CCb { CFo m_f; CFo m_cb; void f_Insert(DMibKeepsArgument CFo &&_f); void f_SetCb(DMibKeepsArgument TCFunction<void (CFo &)> &&_f); void f_Run(); ~CCb(); };
#define IND C.f_Insert(F)
struct COwn { CFo m_f; }; struct CKeep { CKeep(DMibKeepsArgument COwn const &_o); ~CKeep(); COwn m_o; }; struct CKeepV { CKeepV(DMibKeepsArgument CV const &_o); ~CKeepV(); CV m_o; }; struct CKeepR { CKeepR(DMibKeepsArgument COwn const &_o); ~CKeepR(); COwn const &m_r; }; struct CKeepU { CKeepU(CV const &_o); ~CKeepU(); CV m_o; }; struct CSet { CSet(); ~CSet(); void f_Keep(DMibKeepsArgument CV const &_o); void f_Look(CV const &_o); }; inline CKeepV *g_pKeepV; inline CSet g_Set;
void a1() { CD L; COwn C; C.m_f = F; CKeep K(C); } // W known false until 7.2.1g: the keeper ends first
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a2() { CD L; COwn C; C.m_f = F; CKeepR K(C); } // W known false until 7.2.1g: the same, it keeps a reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a3() { CD L; COwn C; CKeep K(C); C.m_f = F; } // W known false until 7.2.1g: kept before it is given anything
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a4() { CD L; CV C; INS; CKeepV K(C); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a5() { CD L; CV C; CKeepV K(C); INS; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a6() { CD L; CV C; INS; CSet S; S.f_Keep(C); } // W known false until 7.2.1g: by a member function of a local
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CD L; CV C; INS; CKeepU K(C); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CKeepV *p; { CD L; CV C; INS; p = new CKeepV(C); } } // W on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'C' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'C''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:47: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w3() { CD L; CV C; INS; static CKeepV K(C); } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w4() { CD L; CV C; INS; CKeepV K(C); g_pKeepV = &K; } // W the store of its address, not what the holder is given
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:54: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:54: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
CKeepV w5() { CD L; CV C; INS; CKeepV K(C); return K; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:52: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void w6() { CSet S; { CD L; CV C; INS; S.f_Keep(C); } } // W the keeper ends later
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but what refers to it is kept here in 'S', which is declared in a scope enclosing 'L''s and can {{.*}}
void w7() { CD L; CV C; INS; g_Set.f_Keep(C); } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w8() { CD L; CV C; INS; CKGP K(&C); } // W its address, by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w9() { CD L; CV C; INS; CSet S; S.f_Look(C); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a7(bool b) { CKeepV *p = nullptr; { CD L; CV C; INS; CKeepV K(C); p = &K; if (b) p->m_o.f_Run(); } } // W the same, by a local pointer declared further out
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'C' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'C''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:76: warning: 'K' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'K''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:76: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can {{.*}}
void w10() { CKeepV *p = nullptr; { CD L; CV C; INS; CKeepV K(C); p = &K; g_V = p->m_o; } } // W copied out by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'C' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'C''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:71: warning: 'K' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'K''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:71: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can {{.*}}
void w11() { CD L; CV C; INS; CKeepV K(C); g_V = K.m_o; } // W copied out
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w12() { CD L; CV C; INS; CKeepV K(C); g_pKeepV = new CKeepV(static_cast<CKeepV &&>(K)); } // W moved out
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:66: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:66: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
template <typename T> struct TCRestores { TCRestores(DMibKeepsArgument T &_r, DMibKeepsArgument DMibKeepsCopyOfArgument T const &_New); ~TCRestores(); T &m_r; T m_Old; };
int *a8() { int *p = nullptr; int n = 0; int *q = &n; TCRestores<int *> Set(p, q); return p; } // C? limit: returned before the guard puts the old value back, silent
