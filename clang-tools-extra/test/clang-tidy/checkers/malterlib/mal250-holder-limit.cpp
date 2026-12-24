// RUN: env MALTERLIB_HOLDER_STEPS=60 %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// What a local keeps is followed in a number of steps that grows with the function. One that needs more (here a small
// number, set for the test) is reported once, for the function, and never at a statement. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#define HOLDS DMibResultHoldsCopyOfArgument
namespace NF { template <typename t_C> struct TCFunction; template <typename t_R, typename ...tp_P> struct TCFunction<t_R (tp_P...)> { TCFunction(); ~TCFunction(); TCFunction(DMibKeepsCopyOfArgument TCFunction const &); TCFunction(DMibKeepsCopyOfArgument TCFunction &&); TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction const &); TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction &&); template <typename F> TCFunction(DMibKeepsArgument F &&_f) { mp_p = new auto(_f); } t_R operator () (tp_P...) const; void *mp_p = nullptr; };
template <typename t_C> struct TCUq { TCUq(); TCUq(DMibKeepsArgument TCUq &&); TCUq &operator = (DMibKeepsArgument TCUq &&); ~TCUq(); explicit TCUq(DMibKeepsArgument t_C *_p); t_C *operator -> () const; t_C *m_p; }; }
using FF = NF::TCFunction<void ()>; struct CP { FF m_f; int m_n = 0; }; struct CV { int const *m_p = nullptr; int const *m_q = nullptr; }; struct CKr { CKr(DMibKeepsCopyOfArgument CP const &_p, int _n); ~CKr(); CP m_P; }; struct CD2 { int m_V; CV m_v; int const *m_p; }; void fg_Static(); extern bool g_b;
inline CP g_P; inline CV g_v; inline void *g_pv; inline int g_i; inline FF g_f; inline NF::TCUq<CKr> g_pK; inline FF const *g_pf; inline CV const *g_pV;
#define L_ int L = 0
#define CLO [&] { ++L; }
#ifdef UND
#define D
#else
#define D HOLDS
#endif
CP cp(D FF const &_f) { CP R; R.m_f = _f; return R; } // C body: copied into a member
CP mv(D FF &&_f) { CP R; R.m_f = NMib::fg_Move(_f); return R; } // C body: moved in
NF::TCUq<CKr> ow(D CP const &_p, int _n) { return NF::TCUq<CKr>(new CKr(_p, _n)); } // C body: an owner of a new object
struct CPm : CP { CPm const &f_Self() const; void f_Leave(CP &_o) const; void f_Look() const; FF const &f_F() const; }; CPm cm(D FF const &_f); CP const &fg_Pick(DMibReturnsPart() CP const &_p); void fg_UndP(CP const &_p); void fg_KeepP(DMibKeepsArgument CP const &_p); void fg_KeepC(DMibKeepsCopyOfArgument CP const &_p); struct CW { CP m_p; int m_n = 0; }; inline CW g_W; void fg_Val(CP _p); FF fg_FOf(CP const &_p); using VP = NMib::NContainer::TCVector<CP>; inline VP g_VP;
void fg_Small() { L_; g_f = cp(CLO).m_f; } // W few steps
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it{{.*}}
void fg_Fits() { L_; CP w; w = cp(CLO); w.m_f(); } // C
void fg_Large() { // W once, for the function
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'fg_Large' is too large to verify: what the results that it is given hold (DMibResultHoldsCopyO{{.*}}
	L_; CW w;
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
	w.m_p = cp(CLO); w.m_p.m_f(); // C
}
