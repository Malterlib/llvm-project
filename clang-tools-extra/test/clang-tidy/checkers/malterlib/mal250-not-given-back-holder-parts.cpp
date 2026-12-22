// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibNotGivenBack protects the argument, a part of it and what is reached through it (DEFINITION-2 6.6.5), also of a class that can
// hold a closure, where what it holds is asked too. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
struct CPl { int m_a; }; struct CKey { CPl m_Plain; CPl m_Array[2]; int m_n; CPl *m_pPtr; }; struct CNoP { CPl m_Plain; int m_n; }; inline CPl *g_pPl; inline int g_n; inline int *g_pI; inline CKey *g_pK; struct CHo { CPl *m_p; void f_Keep(CPl *_p); }; inline CHo g_Ho; void fg_Fill(CPl *_p, CPl **_pp); void fg_KeepA(DMibKeepsArgument CPl *_p); void fg_SetI(int &_n);
void f01(DMibNotGivenBack CKey &_k) { g_pPl = &_k.m_Plain; } // W a store of a part's address
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'f01' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f02(DMibNotGivenBack CKey &_k) { fg_KeepA(&_k.m_Plain); } // W a part given to a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'f02' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f03(DMibNotGivenBack CKey &_k) { fg_KeepA(_k.m_pPtr); } // W what it points to
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'f03' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f04(DMibNotGivenBack CKey &_k) { g_Ho = CHo{&_k.m_Plain}; } // W a part in a global object
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f04' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f05(DMibNotGivenBack CKey &_k) { g_Ho.f_Keep(&_k.m_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f05' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f06(DMibNotGivenBack CKey &_k) { fg_SetI(_k.m_n); } // C? limit: a number of it given changeably, silent as at the pushed head
void f07(DMibNotGivenBack CKey &_k) { CPl *p = &_k.m_Plain; fg_KeepA(p); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'f07' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f08(DMibNotGivenBack CNoP &_k) { fg_KeepA(&_k.m_Plain); } // W no holder: the older question
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'f08' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void f09(DMibNotGivenBack CKey const &_k) { fg_KeepA(_k.m_pPtr); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'f09' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
CPl *f10(DMibNotGivenBack CKey &_k) { return &_k.m_Plain; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'f10' is declared not to give back what '_k' is given (DMibNotGivenBack), but what it returns here may be that argument, {{.*}}
void f11(DMibNotGivenBack CKey &_k) { _k.m_Plain.m_a = 1; _k.m_n = _k.m_pPtr->m_a; } // C
// Each value into each way out: the part or what is reached through the argument leaves, whatever the holder keeps.
struct CNext { CPl *m_pPtr; }; struct CKey3 { CPl m_Plain; CPl m_Array[2]; CPl *m_pPtr; CNext *m_pNext; unsigned long m_Address; void f_Reg(CPl *_p); void f_Look(); CPl *f_Get(); }; CPl *fg_PlainOf(CKey3 *_p); void fg_KeepC(DMibKeepsArgument CPl const *_p);
void g01(DMibNotGivenBack CKey3 &_k) { fg_KeepA(&_k.m_Array[1]); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g01' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g02(DMibNotGivenBack CKey3 &_k) { fg_KeepC(&_k.m_Plain); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g02' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g03(DMibNotGivenBack CKey3 &_k) { CPl *p; fg_Fill(&_k.m_Plain, &p); } // W undeclared, changeably
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'g03' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g04(DMibNotGivenBack CKey3 &_k) { g_Ho.f_Keep(_k.m_pNext->m_pPtr); } // W two levels, on a global
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'g04' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g05(DMibNotGivenBack CKey3 &_k) { g_Ho = CHo{_k.m_pPtr}; } // W a global object
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g05' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g06(DMibNotGivenBack CKey3 &_k) { fg_KeepA(fg_PlainOf(&_k)); } // W an undeclared call's result
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g06' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'g06' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g07(DMibNotGivenBack CKey3 &_k) { fg_KeepA(reinterpret_cast<CPl *>(_k.m_Address)); } // W an address held as an integer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g07' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g08(DMibNotGivenBack CKey3 &_k) { fg_KeepA(g_n ? _k.m_pPtr : nullptr); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g08' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g09(DMibNotGivenBack CKey3 &_k) { fg_KeepA(_k.f_Get()); } // W what its own function gives
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g09' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g10(DMibNotGivenBack CKey3 &_k) { _k.f_Look(); } // C its own function
void g11(DMibNotGivenBack CKey3 &_k) { _k.f_Reg(&_k.m_Plain); } // W a part of it given to itself: not told; reported at the pushed head too
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g11' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
void g12(DMibNotGivenBack CKey3 &_k, CKey3 &_o) { _o.f_Reg(&_k.m_Plain); } // W to another
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'g12' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
