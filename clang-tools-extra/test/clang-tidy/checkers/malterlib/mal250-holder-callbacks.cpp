// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a local holder is given to keep is asked what it does with the content: a visitor, also by a pointer or its interface. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; static void fs_Take(CV &_o); static void fs_TakeC(CV const &_o); void f_GiveTo(CV &_o); CV &operator << (CV &_o); void operator () (); CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
#define KCopy [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CVis { void f_On(CFo &_f) { g_f = _f; } }; struct CVisF { void operator () (CFo &_f) const { g_f = _f; } }; struct CVisI { virtual void f_On(CFo &_f) = 0; }; struct CVisD : CVisI { void f_On(CFo &_f) override { g_f = _f; } }; struct CCb { CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); void f_SetVP(DMibKeepsArgument CVis *_p); void f_SetVC(DMibKeepsArgument CVis const &_v); void f_SetI(DMibKeepsArgument CVisI *_p); void f_SetFP(DMibKeepsArgument CVisF const *_p); void f_SetF(DMibKeepsArgument CVisF const &_f); void f_Run(); ~CCb(); }; inline CVis g_Vis; inline CVisF g_VisF; inline CVisD g_VisD;
struct CNd; struct CReg { CNd *m_p; ~CReg(); }; inline CReg g_Reg; struct CRegH { CReg *m_p; }; struct CNd { CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); void f_Attach(CRegH const &_h); void f_AttachV(CRegH _h); void f_AttachPP(CReg *const &_h); void f_AttachK(DMibKeepsArgument CReg &_r); template <typename T> void f_AttachT(DMibKeepsArgument T &&_r); CNd(); ~CNd(); };
// callbacks that are kept
void c01() { CD L; CCb C; C.f_SetVP(&g_Vis); INS; C.f_Run(); } // W a visitor by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c02() { CD L; CCb C; C.f_SetVC(g_Vis); INS; C.f_Run(); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c03() { CD L; CCb C; C.f_SetI(&g_VisD); INS; C.f_Run(); } // W by its interface
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c04() { CD L; CCb C; C.f_SetFP(&g_VisF); INS; C.f_Run(); } // W a functor by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c05() { CD L; CCb C; C.f_SetF(g_VisF); INS; C.f_Run(); } // W a functor
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// a handle to const
void h01() { CD L; CNd C; C.f_Attach(CRegH{&g_Reg}); INS; } // W stores its address through the handle
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h02() { CD L; CNd C; C.f_AttachV(CRegH{&g_Reg}); INS; } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h03() { CD L; CNd C; C.f_AttachPP(&g_Reg); INS; } // W a reference to a pointer that is const
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void h04() { CD L; CNd C; C.f_AttachK(g_Reg); INS; } // W declared to keep it, changeably
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void h05() { CD L; CNd C; C.f_AttachT(g_Reg); INS; } // W by a forwarding reference
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// another name of a local that ends later
void n01() { CV A; CD L; CV &r = A; CV D; D.f_Insert(F); r = D; } // W A ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n02() { CD L; CV A; CV &r = A; CV D; D.f_Insert(F); r = D; g_V = A; } // W A leaves
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n03() { CD L; CV &r = g_V; CV D; D.f_Insert(F); r = D; } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void n04() { CD L; CV A; CV &r = A; CV D; D.f_Insert(F); r = D; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
