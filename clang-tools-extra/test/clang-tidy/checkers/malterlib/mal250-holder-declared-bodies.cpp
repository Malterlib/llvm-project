// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The body of a function whose changeable holder parameter is declared DMibNotGivenBack is judged by what it does with it (R88). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
void fg_Un(CV &_v); void fg_UnC(CV const &_v); struct CG { CV &m_r; CG(CV &_r); ~CG(); };
int b01(DMibNotGivenBack CV &_x) { g_V = _x; return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'b01' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b02(DMibNotGivenBack CV &_x) { CV &r = _x; g_V = r; return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'b02' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b03(DMibNotGivenBack CV &_x) { g_pV = &_x; return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'b03' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b04(DMibNotGivenBack CV &_x) { [&] { g_V = _x; }(); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'b04' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b05(DMibNotGivenBack CV &_x) { fg_Un(_x); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'b05' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b06(DMibNotGivenBack CV &_x) { _x.f_ForEach([](CFo &f) { g_f = f; }); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'b06' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b07(DMibNotGivenBack CV &_x) { CV D = _x; g_V = D; return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'b07' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b08(DMibNotGivenBack CV &_x) { CG g(_x); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'b08' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
CFo &b09(DMibNotGivenBack CV &_x) { return _x.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'b09' is declared not to give back what '_x' is given (DMibNotGivenBack), but what it returns here may be that argument, {{.*}}
int b10(DMibNotGivenBack CV &_x) { g_f = _x.f_Get(); return 0; } // W a getter's result
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'b10' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b11(DMibNotGivenBack CV &_x) { g_f = *_x.f_Ptr(); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'b11' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'b11' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b12(DMibNotGivenBack CV &_x, CV &_o) { _o = _x; return 0; } // W another parameter
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'b12' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b13(DMibNotGivenBack CV *_p) { g_V = *_p; return 0; } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'b13' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b14(DMibNotGivenBack CV &_x) { CFo f = _x.f_Get(); g_f = f; return 0; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'b14' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b15(DMibNotGivenBack CV &_x) { static CFo f; f = _x.f_Get(); return 0; } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'b15' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
CFo b16(DMibNotGivenBack CV &_x) { return _x.f_Get(); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'b16' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'b16' is declared not to give back what '_x' is given (DMibNotGivenBack), but what it returns here may be that argument, {{.*}}
int b17(DMibNotGivenBack CV &_x) { fg_UnC(_x); return 0; } // W to const (7.5.3c)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'b17' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b18(DMibNotGivenBack CV &_x) { g_V.f_Insert(static_cast<CFo &&>(_x.m_f)); return 0; } // W kept by a global
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'b18' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int b19(DMibNotGivenBack CV &_x) { fg_Swap2(_x, g_V); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'b19' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part of {{.*}}
int d01(DMibNotGivenBack CV &_x) { _x.f_Run(); return _x.m_n; } // C
int d02(DMibNotGivenBack CV &_x) { _x.f_Get()(); _x.m_n = 2; return 0; } // C
int d03(DMibNotGivenBack CV &_x) { CFo f = _x.f_Get(); f(); return 0; } // C
int d04(DMibNotGivenBack CV &_x) { d01(_x); return 0; } // C
int d05(DMibNotGivenBack CV &_x) { _x = CV(); return 0; } // C
int d06(DMibNotGivenBack CV *_p) { if (_p) _p->f_Run(); return 0; } // C
