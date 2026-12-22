// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A holder given to a parameter declared to keep it, by a reference to const or a changeable one, is kept by the local that is
// made or called on until that ends (R121). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
#define BEYOND [[clang::annotate("malterlib-keeps-argument-beyond-object")]]
struct CKG { CV const &m_r; CKG(DMibKeepsArgument CV const &_r); CKG(CKG const &); ~CKG(); void f_Go(); CV const &f_Get() const; void f_Give(CV &_o) const; }; struct CKR { CV &m_r; CKR(DMibKeepsArgument CV &_r); ~CKR(); }; struct CKS { CV const *m_p = nullptr; CKS(); CKS(CKS const &); CKS &operator = (CKS const &); ~CKS(); void f_Refer(DMibKeepsArgument CV const &_r); void f_Go(); }; inline CKS g_KS; inline CKG *g_pKG; inline CKS *g_pKS; void fg_SwapK(CKS &, CKS &); struct CKB { CKB(BEYOND CV const &_r); ~CKB(); }; struct CKBB { CKBB(DMibKeepsArgument BEYOND CV const &_r); ~CKBB(); }; struct CHasK { CKG m_g; int m_n; }; struct CKU { CV const &m_r; CKU(CV const &_r); ~CKU(); }; void fg_TakeK(CKG const &_g); void fg_RegK(CKG *_p); struct CMK { CKS m_K; ~CMK(); };
// the claim: the plain form
void a01() { CD L; CV C; INS; } // W known false until 7.2.1g: nothing keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CD L; CV C; CKG g(C); INS; } // W known false until 7.2.1g: R121
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { CD L; CV C; INS; CKG g(C); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04() { CD L; CV C; CKR g(C); INS; } // W known false until 7.2.1g: by a changeable reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { CD L; CV C; CKS S; S.f_Refer(C); INS; S.f_Go(); } // W known false until 7.2.1g: by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CD L; CV C; CKU g(C); INS; } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// the keeper outlives the content
void b01() { CV C; CKG g(C); { CD L; INS; } } // W L ends first
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what refers to it is kept here in 'g', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 'C', which is declared in a scope enclosing 'L''s and can {{.*}}
void b02() { CV C; CKG g(C); { CD L; INS; } g.f_Go(); } // W and is used
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what refers to it is kept here in 'g', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 'C', which is declared in a scope enclosing 'L''s and can {{.*}}
void b03() { CKS S; { CD L; CV C; INS; S.f_Refer(C); } S.f_Go(); } // W a keeper of an outer scope
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'S', which is declared in a scope enclosing 'L''s and can {{.*}}
void b04() { CKS S; CD L; CV C; S.f_Refer(C); INS; } // W declared before L
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b05() { CD L; CV C; static CKG g(C); INS; } // W a static keeper
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b06() { CD L; CV C; auto *p = new CKG(C); INS; (void)p; } // W on the heap, by a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b07() { CD L; CV C; g_pKG = new CKG(C); INS; } // W on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CKG b08() { CD L; CV C; CKG g(C); INS; return g; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CKG b09() { CD L; CV C; INS; return CKG(C); } // W returned at once
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
void b10() { CD L; CV C; CKS S; S.f_Refer(C); INS; g_KS = S; } // W copied into a global
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b11() { CD L; CV C; CKS S; S.f_Refer(C); INS; g_KS = static_cast<CKS &&>(S); } // W moved into one
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b12() { CD L; CV C; CKS S; S.f_Refer(C); fg_SwapK(S, g_KS); INS; } // W swapped with one
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b13() { CKS T; CD L; CV C; CKS S; S.f_Refer(C); INS; T = S; } // W copied into a local that ends later
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b14() { CD L; CV C; g_KS.f_Refer(C); INS; } // W a global keeper
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b15() { CD L; CV C; CKG g(C); INS; g_V = g.f_Get(); } // W what it holds, by its getter
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b16() { CD L; CV C; CKG g(C); INS; g_V = g.m_r; } // W by its member
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b17() { CD L; CV C; CKG g(C); INS; g.f_Give(g_V); } // W given a global
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b18() { CD L; CV C; CKG g(C); INS; g_pKG = &g; } // W its address in a global: the keeper is reported itself
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:49: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:49: warning: 'g' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void b19() { CD L; CV C; CKG g(C); fg_RegK(&g); INS; } // W its address given to an undeclared function
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b20() { CD L; CV C; CKG g(C); INS; throw g; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b21() { CD L; CV C; CKB g(C); INS; } // W beyond the object
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b22() { CD L; CV C; CKBB g(C); INS; } // W known false until 7.2.1g: limit: kept beyond the object too, which this line does not read
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b23() { CD L; CV C; CKG g(C); INS; auto l = [g] { (void)g; }; g_f = l; } // W copied into a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b24() { CD L; CV C; new CKS; auto *p = new CKS; p->f_Refer(C); INS; } // W a member function of one on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b25() { CMK M; CD L; CV C; M.m_K.f_Refer(C); INS; } // W a member of a local that ends later
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b26() { CD L; CV C; CKG const &r = CKG(C); INS; g_V = r.m_r; } // W an extended temporary, read out
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b27() { CD L; CV C; CKS a[2]; a[1].f_Refer(C); INS; g_KS = a[1]; } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b28(CKS &_k) { CD L; CV C; _k.f_Refer(C); INS; } // W a parameter's keeper
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b29() { CD L; CV C; CKG g(C); INS; CKS *p = nullptr; { CKS S; S.f_Refer(C); p = &S; } g_KS = *p; } // W copied out by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'S' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'S''s and can {{.*}}
void b30() { CD L; CV C; CKG g(C); INS; CKG *p = &g; g_V = p->f_Get(); } // W by a pointer to the keeper
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b31() { CD L; CV C; CKG g(C); INS; CKG *p = &g; g_pKG = new CKG(*p); } // W the keeper copied on the heap by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// clean
void c01() { CD L; CV C; CMK M; M.m_K.f_Refer(C); INS; } // W known false until 7.2.1g: a member of a local that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c02() { CD L; CV C; CKG g(C); CKG h(g); INS; h.f_Go(); } // W known false until 7.2.1g: a copy that ends first too
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c03() { CKG *p = nullptr; { CD L; CV C; CKG g(C); p = &g; INS; p->f_Go(); } } // W the store of its address, by the lifetime rule
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'C' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'C''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:60: warning: 'g' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'g''s and can {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:64: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c04() { CD L; CV C; fg_TakeK(CKG(C)); INS; } // W a temporary keeper: known false
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c05() { CD L; CV C; CHasK H{CKG(C), 1}; INS; } // W known false until 7.2.1g: in an aggregate that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
