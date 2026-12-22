// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// DMibNotGivenBack on a class that can hold a closure: what is done with it, a part of it and what its functions give. W: reported, C: clean.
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
struct CPl { int m_a; }; struct CPlH { CPl *m_p; CPlH(); CPlH(CPlH const &); }; struct CKey { CPl m_Plain; CPl *m_pPtr; CFo m_f; CPlH f_GetH(); CPlH &f_GetHR(); CPl *f_GetP(); void f_Run(); void f_Out(CPl *_p); void f_OutH(CPlH const &_h); CKey &operator << (CPl *_p); }; inline CPlH g_H; inline CPl *g_pPl; inline CPlH *g_pH; struct CHM { CPlH m_H; CHM(CPlH const &_h); }; inline CHM *g_pHM;
// (c) kept: the object a member function is called on
int t01(DMibNotGivenBack CV &_x) { _x.f_GiveTo(g_V); return 0; } // W given a global beside it
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 't01' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t02(DMibNotGivenBack CV &_x) { _x << g_V; return 0; } // W by an operator
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 't02' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t03(DMibNotGivenBack CV &_x) { _x.fs_Take(_x); return 0; } // W a static member function given it
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 't03' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t04(DMibNotGivenBack CV &_x) { CV::fs_TakeC(_x); return 0; } // W with the option: to const
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 't04' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t05(DMibNotGivenBack CV &_x) { g_V.f_GiveTo(_x); return 0; } // W given to another's function, changeably
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 't05' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t06(DMibNotGivenBack CKey &_k) { static CPlH s_H(_k.f_GetH()); return 0; } // W a copy of what it gives, in a static
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 't06' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t07(DMibNotGivenBack CKey &_k) { g_pH = new CPlH(_k.f_GetH()); return 0; } // W on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 't07' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t08(DMibNotGivenBack CKey &_k) { g_pH = new CPlH(_k.f_GetHR()); return 0; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 't08' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t09(DMibNotGivenBack CKey &_k) { g_H = _k.f_GetH(); return 0; } // W assigned
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 't09' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t10(DMibNotGivenBack CKey &_k) { g_pPl = _k.f_GetP(); return 0; } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 't10' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t11(DMibNotGivenBack CKey &_k) { g_V.f_Get(); CKey c; c.f_Out(_k.m_pPtr); return 0; } // W given to another's function
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 't11' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t12(DMibNotGivenBack CKey &_k) { _k.f_Out(&_k.m_Plain); return 0; } // W as at the pushed head: not told
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 't12' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t13(DMibNotGivenBack CKey &_k) { CKey &r = _k; g_pH = new CPlH(r.f_GetH()); return 0; } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 't13' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t14(DMibNotGivenBack CKey &_k) { g_pHM = new CHM(_k.f_GetH()); return 0; } // W given to a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 't14' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int t15(DMibNotGivenBack CKey &_k) { throw CPlH(_k.f_GetH()); } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 't15' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int d01(DMibNotGivenBack CV &_x) { _x(); _x.f_Run(); return 0; } // C
int d02(DMibNotGivenBack CV &_x) { _x.m_f(); return 0; } // C a part
int d03(DMibNotGivenBack CV &_x) { CV &r = _x; r.f_Run(); return 0; } // C a reference to it
int d04(DMibNotGivenBack CV &_x) { CV *p = &_x; p->f_Run(); return 0; } // W as at the pushed head: not told
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'd04' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int d05(DMibNotGivenBack CV &_x) { _x.f_Get()(); return 0; } // C what a getter gives, run
int d06(DMibNotGivenBack CKey &_k) { CPlH h(_k.f_GetH()); return h.m_p->m_a; } // C a local copy
int d07(DMibNotGivenBack CV &_x) { auto l = [&] { _x.f_Run(); }; l(); return 0; } // W as at the pushed head: not told
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'd07' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
