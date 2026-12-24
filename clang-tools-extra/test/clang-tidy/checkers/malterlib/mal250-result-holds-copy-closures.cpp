// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, given by a closure, followed to its calls. W is a defect, C is right.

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
struct CPm : CP { CPm const &f_Self() const; void f_Leave(CP &_o) const; void f_Look() const; FF const &f_F() const; }; CPm cm(D FF const &_f); CP const &fg_Pick(DMibReturnsPart() CP const &_p); void fg_UndP(CP const &_p); void fg_KeepP(DMibKeepsArgument CP const &_p); void fg_KeepC(DMibKeepsCopyOfArgument CP const &_p); struct CW { CP m_p; int m_n = 0; }; inline CW g_W; void fg_Val(CP _p); FF fg_FOf(CP const &_p); using VP = NMib::NContainer::TCVector<CP>; inline VP g_VP; struct CHm { CP m_P; void f(D FF const &_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:519: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
#include "malterlib-runs-in-place.h"
// C. the result of a closure, followed to its calls: with the declaration, and (d) of a plain holder without
void c01() { L_; auto f = [&] { return cp(CLO); }; g_P = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c02() { L_; auto f = [&] { return cp(CLO); }; f().m_f(); } // C
void c03() { L_; auto f = [&] { return cp(CLO); }; auto g = [&] { return f(); }; g_P = g(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c04() { L_; auto f = [&] { return cp(CLO); }; auto g = [&] { return f(); }; g().m_f(); } // C
void c05() { L_; auto f = [&] { return cp(CLO); }; auto h = f; g_P = h(); } // W a copy of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c06() { L_; auto f = [&] { return cp(CLO); }; auto &h = f; g_P = h(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c07() { L_; auto f = [&] { return cp(CLO); }; auto *h = &f; g_P = (*h)(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c08() { L_; auto f = [&] { return cp(CLO); }; auto g = [f] { return f(); }; g_P = g(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c09() { L_; auto f = [&] { return cp(CLO); }; auto g = [k = f] { return k(); }; g_P = g(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c10() { L_; auto f = [&](int _n) { if (_n) return cp(CLO); return CP(); }; f(1).m_f(); g_P = f(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c11() { L_; auto f = [&] { return cp(CLO); }; g_P = f.operator()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c12() { L_; g_P = [&] { return [&] { return cp(CLO); }(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c13() { L_; auto f = [&] { return cp(CLO); }; f().m_f(); f().m_f(); g_P = f(); } // W the third call
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c14() { L_; auto f = [&] { return cp(CLO); }; CP a = f(); CP b = f(); a.m_f(); g_P = b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c15() { CP q; { L_; auto f = [&] { return cp(CLO); }; q = f(); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void c16() { CP q; L_; { auto f = [&] { return cp(CLO); }; q = f(); } q.m_f(); } // W (open) L ends before q: W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { g_P = _f(); } template <typename F> void fg_RunN(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
void c17() { L_; fg_Run([&] { return cp(CLO); }); } // W given to a function that keeps the result
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c18() { L_; auto f = [&] { return cp(CLO); }; fg_Run(f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c19() { L_; auto f = [&]() -> CP { return cp(CLO); }; CP (*p)(decltype(f) &) = [](decltype(f) &_f) { return _f(); }; g_P = p(f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c21() { L_; auto f = [&] { CP r = cp(CLO); return r; }; g_P = f(); } // W a local of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c22() { L_; auto f = [&] { CP r = cp(CLO); return r; }; f().m_f(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c23() { auto f = [&] { L_; return cp(CLO); }; f().m_f(); } // W L ends with the closure's call
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c24() { auto f = [&] { L_; CP r = cp(CLO); return r; }; f().m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c25() { auto f = [&] { L_; return cp(CLO); }; f(); } // W (open) dropped
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c26() { L_; auto f = [&] { return cp(CLO); }; if (g_b) g_P = f(); else f().m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c27() { L_; auto f = [&] { return cp(CLO); }; auto g = [&] { return f(); }; auto h = [&] { return g_b ? g() : f(); }; g().m_f(); f().m_f(); g_P = h(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:152: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// (d) no declaration of this commit
void d01() { L_; FF w = CLO; auto f = [&] { return w; }; g_f = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d02() { L_; FF w = CLO; auto f = [&] { return w; }; f()(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d03() { L_; CP w; w.m_f = CLO; auto f = [&] { return w.m_f; }; g_f = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d04() { L_; CP w; w.m_f = CLO; auto f = [&] { return w; }; CP r = f(); g_P = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d05() { FF q; { L_; FF w = CLO; auto f = [&] { return w; }; q = f(); } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d06() { FF q; { L_; CP w; w.m_f = CLO; auto f = [&] { return w; }; q = f().m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d07() { L_; CP w; w.m_f = CLO; auto f = [&] { return w; }; auto h = f; g_P = h(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'w' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d08() { L_; CP w; w.m_f = CLO; fg_Run([&] { return w; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d09() { L_; CP w; w.m_f = CLO; auto f = [w] { return w; }; g_P = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d10() { L_; CP w; w.m_f = CLO; auto f = [&] { return w; }; auto g = [&] { return f(); }; g_P = g(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d11() { CP w; auto f = [&] { return w; }; { L_; w.m_f = CLO; g_P = f(); w = CP(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d12() { L_; CP w; auto f = [&] { return w; }; g_P = f(); w.m_f = CLO; w.m_f(); } // W (open) before it is given: right
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d13() { L_; CP w; w.m_f = CLO; g_P = [&] { return w; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d14() { L_; CP w; w.m_f = CLO; g_VP.f_Insert([&] { return w; }()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP d15() { L_; CP w; w.m_f = CLO; return [&] { return w; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d16() { L_; CP w; w.m_f = CLO; throw [&] { return w; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d17() { L_; CP w; w.m_f = CLO; CP *p = new CP([&] { return w; }()); g_pv = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d18() { L_; CP w; w.m_f = CLO; auto f = [&]() -> CP const & { return w; }; g_P = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d19() { L_; CP w; w.m_f = CLO; auto f = [&] { return &w; }; g_P = *f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
