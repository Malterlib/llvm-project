// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=TLDEF %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=CAST %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Fix list 21 (reviews/audit-tlpart-5 F1; SOLVER.md "Side branch: lent virtual callees; const call operators'
// captures"): a local given by reference to const for the call alone (CInstruction::LentOperands) stays proven only
// when no function the call can run has a body in the translation unit: the callee; of a call that dispatches, every
// override of it the object can be of (dispatchedMethods), also one defined after the call, in a class template
// specialization, or of a pure virtual function; of a specialization, the pattern it is instantiated from (an `extern
// template` one). W: wrong code; C: correct code; FP: correct code the default
// reports because a body is seen (it reads none).
// With malterlib-actor-phase's option KeptConstParameters (Assignment 91 item 3, design B; KEPT): the local is lent by the
// callee's declaration, a body or not, and what the callee keeps is reported in the callee; a const it takes away is
// malterlib-cast-away-const's (CAST).
#include "malterlib-actor-phase.h"
struct CD { int m_Value = 0; };
inline CD g_D;
CD *fg_Unknown();
void fg_Need(DMibStaticStorage CD *_p);
struct CPlain { int m_Value; int m_Other; };
thread_local CPlain t_X;
CPlain g_Shared;

namespace N_static
{
struct CV3 { virtual void f_Look(CD *const &_r) const; };
struct CV3D : CV3 { void f_Look(CD *const &_r) const override { const_cast<CD *&>(_r) = fg_Unknown(); } };
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-CAST: :[[@LINE-2]]:65: warning: const is taken away here from what '_r' refers to, which its{{.*}}
void s1(CV3 const &_v) { CD *p = &g_D; _v.f_Look(p); fg_Need(p); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duratio{{.*}}
struct CV4 { virtual void f_Look(CD *const &_r) const; };
void s2(CV4 const &_v) { CD *p = &g_D; _v.f_Look(p); fg_Need(p); } // C: no override
template <typename U> struct TCV { virtual void f_Look(U *const &_r) const; };
template <typename U> struct TCVD : TCV<U> { void f_Look(U *const &_r) const override { const_cast<U *&>(_r) = fg_Unknown(); } };
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-CAST: :[[@LINE-2]]:89: warning: const is taken away here from what '_r' refers to, which its{{.*}}
inline TCVD<CD> g_Inst;
void s3(TCV<CD> const &_v) { CD *p = &g_D; _v.f_Look(p); fg_Need(p); } // W: an override in a class template specialization
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
template <typename U> void fg_Ext(U *const &_r) { const_cast<U *&>(_r) = fg_Unknown(); }
extern template void fg_Ext<CD>(CD *const &);
void s4() { CD *p = &g_D; fg_Ext(p); fg_Need(p); } // W: the pattern of an `extern template` specialization (old: missed)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:46: warning: '_p' is declared to point to what has static storage duratio{{.*}}
struct CVLater { virtual void f_Look(CD *const &_r) const; };
void s5(CVLater const *_v) { CD *p = &g_D; _v->f_Look(p); fg_Need(p); } // W: through a pointer, the override defined after
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duratio{{.*}}
struct CVLaterD : CVLater { void f_Look(CD *const &_r) const override { const_cast<CD *&>(_r) = fg_Unknown(); } };
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-CAST: :[[@LINE-2]]:73: warning: const is taken away here from what '_r' refers to, which its{{.*}}
struct CVF final : CV3 { void f_Look(CD *const &_r) const override; };
void s6(CVF const &_v) { CD *p = &g_D; _v.f_Look(p); fg_Need(p); } // C: a final class's own, no body
void s7(CV3 const &_v) { CD *p = &g_D; _v.CV3::f_Look(p); fg_Need(p); } // C: named, doesn't dispatch
struct CVB { virtual void f_Look(CD *const &_r) const; };
struct CVBD : CVB { void f_Look(CD *const &_r) const override { (void)_r; } };
void s8(CVB const &_v) { CD *p = &g_D; _v.f_Look(p); fg_Need(p); } // FP: a benign override
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duratio{{.*}}
} // namespace N_static

namespace N_tl
{
using T = CPlain;
struct CV1 { virtual void f_Look(T *const &_r) const; };
struct CV2 { virtual void f_Look(T *const &_r) const; };
struct CV2D : CV2 { void f_Look(T *const &_r) const override { (void)_r; } };
struct CV3 { virtual void f_Look(T *const &_r) const; };
struct CV3D : CV3 { void f_Look(T *const &_r) const override { const_cast<T *&>(_r) = &g_Shared; } };
// CHECK-MESSAGES-CAST: :[[@LINE-1]]:64: warning: const is taken away here from what '_r' refers to, which its{{.*}}
struct CV5 { virtual void f_Look(T *const &_r) const = 0; };
struct CV5D : CV5 { void f_Look(T *const &_r) const override { const_cast<T *&>(_r) = &g_Shared; } };
// CHECK-MESSAGES-CAST: :[[@LINE-1]]:64: warning: const is taken away here from what '_r' refers to, which its{{.*}}
struct COp { virtual void operator()(T *const &_r) const; };
struct COpD : COp { void operator()(T *const &_r) const override { const_cast<T *&>(_r) = &g_Shared; } };
// CHECK-MESSAGES-CAST: :[[@LINE-1]]:68: warning: const is taken away here from what '_r' refers to, which its{{.*}}
void fg_WriteRef(T *&_r);
struct CPass { virtual void f_Look(T *const &_r) const; };
struct CPassD : CPass { void f_Look(T *const &_r) const override { fg_WriteRef(const_cast<T *&>(_r)); } };
// CHECK-MESSAGES-CAST: :[[@LINE-1]]:80: warning: const is taken away here from what '_r' refers to, which its{{.*}}
template <typename U> struct TCV { virtual void f_Look(U *const &_r) const; };
template <typename U> struct TCVD : TCV<U> { void f_Look(U *const &_r) const override { const_cast<U *&>(_r) = &g_Shared; } };
// CHECK-MESSAGES-CAST: :[[@LINE-1]]:89: warning: const is taken away here from what '_r' refers to, which its{{.*}}
inline TCVD<T> g_Inst;
template <typename U> void fg_Ext(U *const &_r) { const_cast<U *&>(_r) = &g_Shared; }
extern template void fg_Ext<T>(T *const &);
DMibReturnsThreadLocal T *t1(CV1 const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // C: no override
DMibReturnsThreadLocal T *t2(CV2 const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // FP: a benign override
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:81: warning: 't2' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t3(CV3 const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // W
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:81: warning: 't3' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t4(CV5 const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // W: a pure virtual function
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:81: warning: 't4' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t5(COp const &_v) { T *p = &t_X; _v(p); return p; } // W: a virtual operator (old: missed)
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:74: warning: 't5' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t6(CPass const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // W: given on non-const
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:83: warning: 't6' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t7(TCV<T> const &_v) { T *p = &t_X; _v.f_Look(p); return p; } // W: a class template's
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:84: warning: 't7' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t8() { T *p = &t_X; fg_Ext(p); return p; } // W: `extern template` (old: missed)
// CHECK-MESSAGES-TLDEF: :[[@LINE-1]]:65: warning: 't8' is declared to return thread-local data of the thread t{{.*}}
DMibReturnsThreadLocal T *t9(CV3 const &_v) { T *p = &t_X; _v.CV3::f_Look(p); return p; } // C: named
int *p1(DMibReturnsPart() T *_p, CV1 const &_v) { T *p = _p; _v.f_Look(p); return &p->m_Value; } // C
int *p3(DMibReturnsPart() T *_p, CV3 const &_v) { T *p = _p; _v.f_Look(p); return &p->m_Value; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:83: warning: 'p3' is declared to return a part of what it is given (DMibR{{.*}}
int *pr(DMibReturnsPart() T *_p, CV3 const &_v) { _v.f_Look(_p); return &_p->m_Value; } // W: the parameter itself (old: missed)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'pr' is declared to return a part of what it is given (DMibR{{.*}}
} // namespace N_tl
