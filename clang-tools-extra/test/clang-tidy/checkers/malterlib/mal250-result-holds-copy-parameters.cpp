// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, whose end is asked: a closure's parameter ends with its call,
// after the locals of that call; the function's own after all of them. W is a defect, C is right.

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
// the content of a result against a closure's parameter
CP cq(D FF const &_f);
void p01() { FF q; auto f = [&](int _n) { q = cp([&] { ++_n; }).m_f; }; f(1); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p02() { CP q; auto f = [&](int _n) { q = cp([&] { ++_n; }); }; f(1); q.m_f(); } // W whole
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p03() { CP q; auto f = [&](int _n) { CP r = cp([&] { ++_n; }); q = r; }; f(1); q.m_f(); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void p04() { CP q; auto f = [&](FF _g) { q = cp(_g); }; f([] { }); q.m_f(); } // C (open) nothing in it
void p05() { FF q; auto f = [&](int _n) { auto g = [&] { ++_n; }; q = cp(g).m_f; }; f(1); q(); } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p06() { FF q; auto f = [&](int _n) { FF g = [&] { ++_n; }; q = cp(g).m_f; }; f(1); q(); } // W a named object
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p07() { NMib::NContainer::TCVector<CP> v; auto f = [&](int _n) { v.f_Insert(cp([&] { ++_n; })); }; f(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p08() { FF q; auto f = [&](int *_p) { q = cp([_p] { ++*_p; }).m_f; }; { L_; f(&L); } q(); } // W by copy, of a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p09() { FF q; auto f = [&](int _n) { int M = _n; q = cp([&] { ++M; }).m_f; }; f(1); q(); } // W a local: right on every
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p10() { FF q; auto f = [&](int _n) { auto g = [&](int _m) { q = cp([&] { ++_n; }).m_f; }; g(1); }; f(1); q(); } // W the outer closure's
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p11() { auto f = [&](int _n) { FF q; auto g = [&] { q = cp([&] { ++_n; }).m_f; }; g(); q(); }; f(1); } // C the local ends with the same call
void p12() { FF q; [&](int _n) { q = cp([&] { ++_n; }).m_f; q(); }(1); } // W (open) not called after: W allowed
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p13() { FF q; auto f = [&](int _n) { FF &r = q; r = cp([&] { ++_n; }).m_f; }; f(1); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p14() { FF q; auto f = [&](CV _v) { q = cp([&] { _v.m_p = nullptr; }).m_f; }; f(CV()); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p15() { FF q; auto f = [&](int &_n) { q = cp([&] { ++_n; }).m_f; }; { L_; f(L); } q(); } // W a reference parameter: the caller's L
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p16() { FF q; auto f = [&](int &_n) { q = cp([&] { ++_n; }).m_f; }; L_; f(L); q(); } // W L ends before q
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p17() { L_; FF q; auto f = [&](int &_n) { q = cp([&] { ++_n; }).m_f; }; f(L); q(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p18() { CP q; [&](int _n) { q.m_f = mv([&] { ++_n; }).m_f; }(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p19() { FF q; for (int i = 0; i < 2; ++i) [&](int _n) { q = cp([&] { ++_n; }).m_f; }(i); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
template <typename F> void fg_In2(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); }
void p20() { FF q; fg_In2([&](int _n) { q = cp([&] { ++_n; }).m_f; }); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void p21() { FF q; fg_In2([&](int _n) { q = [&] { ++_n; }; }); q(); } // W the plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void p22() { CP q; auto f = [&](int _n) { q.m_f = [&] { ++_n; }; }; f(1); q.m_f(); } // W the plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
namespace NScope {
using V2 = FF;
// A. whose end is asked: a parameter of a closure, a captured pointer, an init capture, other names
void a01() { CW w; auto f = [&](int _n) { w.m_p = cp([&] { ++_n; }); }; f(1); w.m_p.m_f(); } // W a closure's parameter ends with its call
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but what refers to it is kept here in 'w', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a02() { FF q; auto f = [&](int _n) { q = cp([&] { ++_n; }).m_f; }; f(1); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a03() { FF q; auto f = [&](int _n) { q = [&] { ++_n; }; }; f(1); q(); } // W its direct twin
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void a04() { CP q; [&](int _n) { q = mv([&] { ++_n; }); }(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a05() { FF q; [&](CD2 _d) { q = cp([&_d] { ++_d.m_V; }).m_f; }(CD2()); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_d' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a06(int _n) { FF q; q = cp([&] { ++_n; }).m_f; q(); } // C the function's own parameter
void a07() { FF q; { L_; auto &r = q; r = cp(CLO).m_f; } q(); } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a08() { CP q; { L_; auto *p = &q; p->m_f = cp(CLO).m_f; } q.m_f(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a09() { FF q, r; { L_; (g_b ? q : r) = cp(CLO).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a10() { FF q; { L_; [&](FF &_o) { _o = cp(CLO).m_f; }(q); } q(); } // W by a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a11() { FF q; { L_; [&](FF *_o) { *_o = cp(CLO).m_f; }(&q); } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a12() { FF q; { L_; auto s = [&](FF &_o) { _o = cp(CLO).m_f; }; s(q); } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a13() { FF q; { L_; FF t; auto s = [&](FF &_o) { _o = cp(CLO).m_f; }; s(t); t(); } } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a14() { FF q; { L_; q = cp([p = &L] { ++*p; }).m_f; } q(); } // W init capture, by member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a15() { CP q; { L_; q = cp([p = &L] { ++*p; }); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void a16() { CP q; { L_; q = cp([&r = L] { ++r; }); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a17() { FF q; { L_; auto i = CLO; q = cp([i] { i(); }).m_f; } q(); } // W a closure captured
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a18() { FF q; { L_; FF i = CLO; q = cp([i] { i(); }).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a19() { FF q; { L_; FF i = CLO; q = cp([i = NMib::fg_Move(i)] { i(); }).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a20() { int *p; FF q; { L_; p = &L; q = cp([p] { ++*p; }).m_f; } q(); } // W the pointer lives, what it points to doesn't
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
void a21() { int *p; CP q; { L_; p = &L; q = cp([p] { ++*p; }); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void a22() { int *p; { L_; p = &L; g_i = 1; CP q = cp([p] { ++*p; }); q.m_f(); } } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scop{{.*}}
void a23() { L_; int *p = &L; g_P = cp([p] { ++*p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a24() { FF q; for (int i = 0; i < 2; ++i) q = cp([&] { ++i; }).m_f; q(); } // W a loop's variable
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a25() { FF q; if (int i = g_i) q = cp([&] { ++i; }).m_f; q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a26() { FF q; try { fg_Static(); } catch (int i) { q = cp([&] { ++i; }).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a27() { FF q; int A[2]; for (int &i : A) q = cp([&] { ++i; }).m_f; q(); } // W (open) the array lives: false is allowed
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a28() { FF q; { CV v; auto &[a, b] = v; q = cp([&] { a = nullptr; }).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a29() { L_; CP const &r = cp(CLO); g_f = r.m_f; } // W an extended temporary
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a30() { L_; auto [f, n] = cp(CLO); g_f = f; } // W bindings
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a31() { L_; auto &&[f, n] = cp(CLO); g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a32() { L_; auto [f, n] = cp(CLO); f(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a33() { L_; CP *p = new CP(cp(CLO)); g_pv = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a34() { L_; g_P = CP{cp(CLO)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a35() { L_; g_P = {cp(CLO)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a36() { CP q; { L_; CP r = cp(CLO); q = r; } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void a37() { FF q; { L_; CP r = cp(CLO); q = NMib::fg_Move(r).m_f; } q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a38() { L_; thread_local CP s; s = cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a39() { FF q; auto f = [&](auto _n) { q = cp([&] { ++_n; }).m_f; }; f(1); q(); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a40() { CW w; auto f = [&](CW &_w, int _n) { _w.m_p = cp([&] { ++_n; }); }; f(w, 1); w.m_p.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_n' ends with its scope, but what refers to it is kept here in 'w', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void a41() { CP r; auto f = [&](int _n) { r = cp([&] { ++_n; }); }; f(1); g_P = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_n' ends with its scope, but what refers to it is kept here in 'r', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:81: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void a42() { FF q; auto f = [&](FF _g) { q = cp(_g).m_f; }; L_; f(CLO); q(); } // W a function object by value
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a43() { FF q; auto f = [&](CV _v) { CV u; u = _v; g_i = 1; q = cp([&] { u.m_p = nullptr; }).m_f; }; f(CV()); q(); } // W a local of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'u' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
