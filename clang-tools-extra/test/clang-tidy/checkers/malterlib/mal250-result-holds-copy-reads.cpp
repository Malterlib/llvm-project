// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, what the closure refers to, what else the result refers to (the body), and the declaration, which
// speaks of its own argument only: what the result can hold of the others is judged as without it. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#define HOLDS DMibResultHoldsCopyOfArgument
namespace NF { template <typename t_C> struct TCFunction; template <typename t_R, typename ...tp_P> struct TCFunction<t_R (tp_P...)> { TCFunction(); ~TCFunction(); TCFunction(DMibKeepsCopyOfArgument TCFunction const &); TCFunction(DMibKeepsCopyOfArgument TCFunction &&); TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction const &); TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction &&); template <typename F> TCFunction(DMibKeepsArgument F &&_f) { mp_p = new auto(_f); } t_R operator () (tp_P...) const; void *mp_p = nullptr; };
template <typename t_C> struct TCUq { TCUq(); TCUq(DMibKeepsArgument TCUq &&); TCUq &operator = (DMibKeepsArgument TCUq &&); ~TCUq(); explicit TCUq(DMibKeepsArgument t_C *_p); t_C *operator -> () const; t_C *m_p; }; }
using FF = NF::TCFunction<void ()>; struct CP { FF m_f; int m_n = 0; }; struct CV { int const *m_p = nullptr; int const *m_q = nullptr; }; struct CKr { CKr(DMibKeepsCopyOfArgument CP const &_p, int _n); ~CKr(); CP m_P; }; struct CD2 { int m_V; CV m_v; int const *m_p; }; void fg_Static(); extern bool g_b;
inline CP g_P; inline CV g_v; inline void *g_pv; inline int g_i; inline FF g_f; inline NF::TCUq<CKr> g_pK; inline FF const *g_pf; inline CV const *g_pV;
#define L_ int L = 0
#define CLO [&] { ++L; }
#define D HOLDS
CP cp(D FF const &_f) { CP R; R.m_f = _f; return R; } // C body: copied into a member
CP mv(D FF &&_f) { CP R; R.m_f = NMib::fg_Move(_f); return R; } // C body: moved in
NF::TCUq<CKr> ow(D CP const &_p, int _n) { return NF::TCUq<CKr>(new CKr(_p, _n)); } // C body: an owner of a new object
struct CPm : CP { CPm const &f_Self() const; void f_Leave(CP &_o) const; void f_Look() const; FF const &f_F() const; }; CPm cm(D FF const &_f); CP const &fg_Pick(DMibReturnsPart() CP const &_p); void fg_UndP(CP const &_p); void fg_KeepP(DMibKeepsArgument CP const &_p); void fg_KeepC(DMibKeepsCopyOfArgument CP const &_p); struct CW { CP m_p; int m_n = 0; }; inline CW g_W; void fg_Val(CP _p); FF fg_FOf(CP const &_p); using VP = NMib::NContainer::TCVector<CP>; inline VP g_VP; struct CHm { CP m_P; void f(D FF const &_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:519: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// a result that no local is made of
struct CPr { FF m_a; FF m_b; }; template <typename T> struct TCOp { T m_v; bool m_b; }; TCOp<CP> op(D FF const &_f); CP two(D FF const &_f, int const &_r); CP three(D FF const &_f, int &_r); CP cpP(D FF const *_p); CV cv(D CV const &_v); CV cvv(D CV _v); struct CMk { CP f_M(D FF const &_f); static CP fs_M(D FF const &_f); CP operator () (D FF const &_f) const; virtual CP f_V(D FF const &_f); }; CP cpd(D FF const &_f = FF()); template <typename T> CP cpt(D T const &_f) { CP R; R.m_f = _f; return R; } struct CB { CP m_p; }; CB ncb(D CP const &_p); void fg_May(); inline CPr g_pr; inline CP *g_pp;
// what the closure refers to through a pointer it copies
void a01() { int *p = nullptr; CP Out; { L_; p = &L; Out = cp([p] { ++*p; }); } Out.m_f(); } // W L ends before Out
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but what refers to it is kept here in 'Out', which is declared in a sc{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:64: warning: 'L' ends with its scope, but what refers to it is kept here in 'Out', which is declared in a sc{{.*}}
void a02() { int *p = nullptr; FF Out; { L_; p = &L; Out = cp([p] { ++*p; }).m_f; } Out(); } // W a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
void a03() { int *p = nullptr; FF Out; { L_; p = &L; auto l = [p] { ++*p; }; Out = cp(l).m_f; } Out(); } // W named
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a04() { L_; int *p = &L; g_f = cp([p] { ++*p; }).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a05() { L_; int *p = &L; g_P = cp([p] { ++*p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a06() { L_; int *p = &L; g_f = cp([q = p] { ++*q; }).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a07() { L_; g_f = cp([q = &L] { ++*q; }).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a08() { L_; int &r = L; g_f = cp([&r] { ++r; }).m_f; } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a09() { FF Out; { L_; int &r = L; Out = cp([&r] { ++r; }).m_f; } Out(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a10() { CD2 d{}; d.m_p = &d.m_V; g_f = cp([d] { (void)*d.m_p; }).m_f; } // W a copy that refers back
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'd' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a11() { int A[2]; auto [x, y] = A; g_f = cp([&x] { ++x; }).m_f; } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '[x, y]' ends with its scope, but a view of it (its address, a reference to it or to a part of {{.*}}
void a12() { CPr q; L_; q.m_a = CLO; auto [x, y] = q; g_P = cp(x); } // W a binding that holds it
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a13() { CPr q; L_; q.m_a = CLO; auto [x, y] = q; g_f = cp(x).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a14() { CPr q; L_; q.m_a = CLO; g_f = cp(q.m_a).m_f; } // W a member given
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a15() { L_; FF f = CLO; g_f = cp(*&f).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a16() { L_; FF f = CLO; FF *p = &f; g_f = cp(*p).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a17() { L_; FF f = CLO; g_f = cpP(&f).m_f; } // W given by its address
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a18() { L_; FF f = CLO; auto &r = f; g_f = cp(r).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a19() { L_; auto l = CLO; auto k = l; g_f = cp(k).m_f; } // W a copy of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a20() { L_; FF f; if (g_b) f = CLO; g_f = cp(f).m_f; } // W one way
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a21() { L_; g_f = cp(g_b ? FF(CLO) : FF()).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a22() { L_; g_f = (0, cp(CLO)).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a23() { L_; g_f = cp(CLO).m_f, fg_May(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// the kinds of functions
void b01() { L_; g_f = CMk().f_M(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b02() { L_; g_f = CMk::fs_M(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03() { L_; g_f = CMk()(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b04() { L_; g_f = CMk().f_V(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b05() { L_; CP (*q)(FF const &) = cp; g_f = q(CLO).m_f; } // W (open) through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'cp' is declared DMibResultHoldsCopyOfArgument, which its callers rely on, but it is converted {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b06() { L_; g_f = cpt(CLO).m_f; } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07() { L_; g_P = op(CLO).m_v; } // W in an optional
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b08() { L_; TCOp<CP> o = op(CLO); g_P = o.m_v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b09() { L_; g_W.m_p = ncb(cp(CLO)).m_p; } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b10() { L_; CB x = ncb(cp(CLO)); g_P = x.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b11() { L_; g_v = cv(CV{&L}); } // W a plain view
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b12() { L_; CV v{&L}; g_v = cv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b13() { L_; CV v{&L}; g_v = cvv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b14() { L_; g_v.m_p = cv(CV{&L}).m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CV b15() { L_; return cv(CV{&L}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP b16() { L_; return cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
CP b17() { L_; CP R = cp(CLO); return R; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
CP b18() { L_; auto l = [&] { return cp(CLO); }; return l(); } // W through a closure
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void b19() { L_; auto l = [&] { g_P = cp(CLO); }; l(); } // W put whole in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b20() { L_; try { throw cp(CLO); } catch (CP const &p) { g_P = p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b21() { L_; g_pp = new CP{cp(CLO)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b22() { L_; g_pr = CPr{cp(CLO).m_f, FF()}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b23() { L_; CP a[2] = {cp(CLO), CP()}; g_P = a[0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b24() { static CP s; L_; s = cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b25() { L_; auto &r = g_P; r = cp(CLO); } // W a reference to a global
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b26(CP &o_P) { L_; o_P = cp(CLO); } // W the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b27(CP *o_p) { L_; *o_p = cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b28() { L_; g_VP.f_Insert(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b29() { L_; fg_Val(cp(CLO)); } // W (open) by value to an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b30() { L_; if (auto R = cp(CLO); g_b) g_P = R; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b31() { L_; for (auto R = cp(CLO); g_b;) g_P = R; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b32() { L_; g_P = NMib::fg_Move(cp(CLO)); } // W (open) through a move
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b33() { L_; g_P = static_cast<CP &&>(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b34() { L_; (g_b ? g_P : g_W.m_p) = cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b35() { L_; CP R; R = cp(CLO); g_P = R; } // W assigned to a local first
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b36() { L_; CP R = cp(CLO), Q; Q = R; g_P = Q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// the body
CP h01(D FF const &_f, int &_r) { CP R; R.m_f = [&_r] { ++_r; }; return R; } // not yet: W another argument in it
CV h02(D CV const &_v, int &_r) { return CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV h03(D CV const &_v, int const &_r) { return CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but wh{{.*}}
FF const *h04(D FF const &_f) { return &_f; } // W the argument itself
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
struct CRf { FF const &m_r; }; CRf h05(D FF const &_f) { return CRf{_f}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CV h06(D CV const &_v) { return _v; } // C
void h07x(FF const &); CP h07(D FF const &_f) { g_pf = &_f; return CP(); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CP h08(D FF const &_f) { g_f = _f; return CP(); } // C (open) its value kept elsewhere
// right forms
void c01() { L_; CP R = cp(CLO); R.m_f(); } // C
void c02() { L_; cp(CLO).m_f(); } // C
void c03() { static int S; g_P = cp([] { ++S; }); } // C
void c04() { int n = 1; g_P = cp([n] { (void)n; }); } // C a number
void c05() { L_; { CP R = cp(CLO); FF f = R.m_f; f(); } } // C
void c06() { L_; CP R; R = cp(CLO); R.m_f(); } // C
void c07() { L_; { FF Out; Out = cp(CLO).m_f; Out(); } } // C
#define RP DMibReturnsPart()
namespace NL2 {
CV hU(CV const &_v, int &_r) { return CV{&_r}; } // C (open) nothing declared
CV hC(D CV const &_v, int &_r) { return CV{&_r}; } // W the declaration says that the result holds only a copy of _v
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV hP(RP CV const &_v, int &_r) { return CV{&_r}; } // W (open) the part twin
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'hP' is declared to return a part of what it is given (DMibReturnsPart), but what it returns he{{.*}}
CV hC2(D CV const &_v, int *_p) { return CV{_p}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV hP2(RP CV const &_v, int *_p) { return CV{_p}; } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'hP2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
CV hC3(D CV const &_v, CD2 &_d) { return _d.m_v; } // not yet: W
CV dU(CV const &_v, int &_r); CV dC(D CV const &_v, int &_r); CV dP(RP CV const &_v, int &_r); CV dC2(D CV const &_v, int *_p); CV dC3(D CV const &_v, CV _w);
struct CMh { int m_V; CV f_C(D CV const &_v) { return CV{&m_V}; } CV f_CC(D CV const &_v) const; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
void u1() { L_; CV v; g_v = dU(v, L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u2() { L_; CV v; g_v = dC(v, L); } // W (open) trusted: only if hC is reported
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u3() { L_; CV v; g_v = dP(v, L); } // W (open) the same
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u4() { L_; CV v; g_v = dC2(v, &L); } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u5() { L_; CV v; g_v = dC3(v, CV{&L}); } // C (open)
void u6() { CMh m; CV v; g_v = m.f_C(v); } // C (open)
void u7() { L_; CV v; g_v = hC(v, L); } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u8() { L_; CV v; g_v = hU(v, L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// by its address
CP cpP(D FF const *_p); CP upP(FF const *_p); CV cvP(D CV const *_p);
void p1() { L_; FF f = CLO; g_P = cpP(&f); } // W whole
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void p2() { L_; FF f = CLO; g_f = cpP(&f).m_f; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p3() { L_; FF f = CLO; CP R = cpP(&f); g_P = R; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void p4() { L_; FF f = CLO; CP R = cpP(&f); g_f = R.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP p5() { L_; FF f = CLO; return cpP(&f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void p6() { L_; FF f = CLO; g_f = upP(&f).m_f; } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p7() { L_; CV v{&L}; g_v = cvP(&v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void p8() { L_; FF f = CLO; FF const *q = &f; g_f = cpP(q).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p9() { L_; FF f; f = CLO; g_f = cp(f).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p10() { L_; CP P; P.m_f = CLO; g_f = cp(P.m_f).m_f; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p11() { L_; CP P; P.m_f = CLO; g_P = cpP(&P.m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p12() { L_; FF f = CLO; FF const *q = &f; g_P = cpP(q); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
}

namespace NSize { CP cp(D FF const &_f); FF fg_Out(); extern CP g_Q;
// how often something is asked, and how large the function is, changes nothing
void s01() { L_; CP w, v; v = w = cp(CLO); v.m_f(); v = w = cp(CLO); w.m_f(); } // C a chain
void s02() { L_; CP w, v; v = w = cp([] {}); g_Q = v; v = w = cp(CLO); v.m_f(); } // not yet: C it left before
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void s03() { L_; CP w, v; v = w = cp(CLO); v.m_f(); g_Q = v; v = w = cp(CLO); v.m_f(); } // W the first
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void s04() { L_; auto l0 = [&] { return cp(CLO); }; auto l1 = [&] { return g_b ? l0() : l0(); }; auto l2 = [&] { return g_b ? l1() : l1(); }; auto l3 = [&] { return g_b ? l2() : l2(); }; auto l4 = [&] { return g_b ? l3() : l3(); }; auto l5 = [&] { return g_b ? l4() : l4(); }; auto l6 = [&] { return g_b ? l5() : l5(); }; auto l7 = [&] { return g_b ? l6() : l6(); }; auto l8 = [&] { return g_b ? l7() : l7(); }; auto l9 = [&] { return g_b ? l8() : l8(); }; auto l10 = [&] { return g_b ? l9() : l9(); }; auto l11 = [&] { return g_b ? l10() : l10(); }; auto l12 = [&] { return g_b ? l11() : l11(); }; auto l13 = [&] { return g_b ? l12() : l12(); }; auto l14 = [&] { return g_b ? l13() : l13(); }; auto l15 = [&] { return g_b ? l14() : l14(); }; auto l16 = [&] { return g_b ? l15() : l15(); }; auto l17 = [&] { return g_b ? l16() : l16(); }; auto l18 = [&] { return g_b ? l17() : l17(); }; auto l19 = [&] { return g_b ? l18() : l18(); }; auto l20 = [&] { return g_b ? l19() : l19(); }; auto l21 = [&] { return g_b ? l20() : l20(); }; auto l22 = [&] { return g_b ? l21() : l21(); }; auto l23 = [&] { return g_b ? l22() : l22(); }; auto l24 = [&] { return g_b ? l23() : l23(); }; l24().m_f(); } // C each called twice by the next
void s05() { L_; auto l0 = [&] { return cp(CLO); }; auto l1 = [&] { return g_b ? l0() : l0(); }; auto l2 = [&] { return g_b ? l1() : l1(); }; auto l3 = [&] { return g_b ? l2() : l2(); }; auto l4 = [&] { return g_b ? l3() : l3(); }; auto l5 = [&] { return g_b ? l4() : l4(); }; auto l6 = [&] { return g_b ? l5() : l5(); }; auto l7 = [&] { return g_b ? l6() : l6(); }; auto l8 = [&] { return g_b ? l7() : l7(); }; auto l9 = [&] { return g_b ? l8() : l8(); }; auto l10 = [&] { return g_b ? l9() : l9(); }; auto l11 = [&] { return g_b ? l10() : l10(); }; auto l12 = [&] { return g_b ? l11() : l11(); }; auto l13 = [&] { return g_b ? l12() : l12(); }; auto l14 = [&] { return g_b ? l13() : l13(); }; auto l15 = [&] { return g_b ? l14() : l14(); }; auto l16 = [&] { return g_b ? l15() : l15(); }; auto l17 = [&] { return g_b ? l16() : l16(); }; auto l18 = [&] { return g_b ? l17() : l17(); }; auto l19 = [&] { return g_b ? l18() : l18(); }; auto l20 = [&] { return g_b ? l19() : l19(); }; auto l21 = [&] { return g_b ? l20() : l20(); }; auto l22 = [&] { return g_b ? l21() : l21(); }; auto l23 = [&] { return g_b ? l22() : l22(); }; auto l24 = [&] { return g_b ? l23() : l23(); }; g_Q = l24(); } // W the same, and it leaves
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
