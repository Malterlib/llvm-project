// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, a result that no local is made of: a member read at once, given on, put into an
// aggregate or a container, or given by a closure, holds what the argument holds like a local made of it. W is a
// defect, C is right. Without the declaration every W here is reported too: writing it turns none of them off.

inline void *operator new(decltype(sizeof(0)), void *_p) noexcept { return _p; }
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
struct CPm : CP { CPm const &f_Self() const; void f_Leave(CP &_o) const; void f_Look() const; FF const &f_F() const; }; CPm cm(D FF const &_f); CP const &fg_Pick(DMibReturnsPart() CP const &_p); void fg_UndP(CP const &_p); void fg_KeepP(DMibKeepsArgument CP const &_p); void fg_KeepC(DMibKeepsCopyOfArgument CP const &_p); struct CW { CP m_p; int m_n = 0; }; inline CW g_W; void fg_Val(CP _p); FF fg_FOf(CP const &_p); using VP = NMib::NContainer::TCVector<CP>; inline VP g_VP;
void n01() { L_; g_f = cp(CLO).m_f; } // W its member
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n02() { L_; g_P.m_f = mv(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n03() { L_; g_P = cm(CLO).f_Self(); } // W what its function gives
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n04() { L_; cm(CLO).f_Leave(g_P); } // W given a global
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n05() { L_; g_f = cm(CLO).f_F(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n06() { L_; g_P = fg_Pick(cp(CLO)); } // W a part by a call
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n07() { L_; fg_UndP(cp(CLO)); } // W an undeclared one (7.5.3c)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n08() { L_; fg_KeepP(cp(CLO)); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n09() { L_; fg_KeepC(cp(CLO)); } // W its copy kept
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n10() { L_; fg_Val(cp(CLO)); } // W by value, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n11() { L_; auto f = cp(CLO).m_f; g_f = f; } // W a member into a local, out
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n12() { L_; auto f = cp(CLO).m_f; f(); } // C the member stays
void n13() { L_; auto &&f = cp(CLO).m_f; g_f = f; } // W extended by its member
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n14() { L_; CW w{cp(CLO)}; g_W = w; } // W in an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n15() { L_; CW w{cp(CLO)}; g_P = w.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n16() { L_; CP a[1] = {cp(CLO)}; g_P = a[0]; } // W in an array
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n17() { L_; auto P = g_b ? cp(CLO) : CP(); g_P = P; } // W a conditional's local
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n18() { L_; g_W = CW{cp(CLO), 1}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n19() { L_; g_W.m_p = (0, cp(CLO)); } // W a comma
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n20() { L_; CP P; P.m_f = CLO; g_P = ow(P, 1)->m_P; } // W out of the new object at once
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n21() { L_; g_f = [&] { return cp(CLO).m_f; }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n22() { L_; auto l = [&] { return cp(CLO); }; auto P = l(); g_P = P; } // W a closure's result in a local
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
FF n23() { L_; return cp(CLO).m_f; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n24() { L_; cm(CLO).f_Look(); } // C
void n25() { L_; cm(CLO).m_f(); } // C run
void n26() { L_; cp(CLO); } // C dropped
void n27() { L_; (void)cp(CLO).m_n; } // C
void n28() { L_; g_f = NMib::fg_Move(cp(CLO)).m_f; } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n29() { L_; auto fT = CLO; g_f = cp(fT).m_f; } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n30() { L_; FF f = CLO; g_f = cp(f).m_f; } // W a named function object
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n31() { L_; g_VP.f_Insert(cp(CLO)); } // W into a global container
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n32() { L_; g_f = mv(FF(CLO)).m_f; } // W a temporary function object
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n33() { L_; CP P; P = cp(CLO); g_f = P.m_f; } // W the assigned local's member
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n34() { L_; int const *p = &L; g_f = cp([p] { g_i = *p; }).m_f; } // W a pointer by copy
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n35() { L_; auto l = [&] { return cp(CLO); }; l().m_f(); } // C stays
struct CO { int m_i; void t01(); void t02(); void t03(); };
void CO::t01() { g_f = cp([this] { ++m_i; }).m_f; } // not yet: W this, as without the declaration
void CO::t02() { g_f = cp([*this] { g_i = m_i; }).m_f; } // C a copy of it
void CO::t03() { cp([this] { ++m_i; }).m_f(); } // C run
void t04() { L_; g_f = cp([&p = L] { ++p; }).m_f; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t05() { L_; g_f = cp([p = &L] { ++*p; }).m_f; } // W a pointer in one
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t06() { L_; g_f = cp([n = L] { g_i = n; }).m_f; } // C a number in one
void t07() { L_; g_f = cp((CLO)).m_f; } // W parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t08(int L) { g_f = cp(CLO).m_f; } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t09(int &L) { g_f = cp(CLO).m_f; } // not yet: W a reference parameter, as without the declaration
void t10() { int a[2] = {}; auto &[x, y] = a; g_f = cp([&] { ++x; }).m_f; } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t11() { L_; auto f = [&] { g_f = cp(CLO).m_f; }; f(); } // W within a closure
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t12() { CP O; { L_; O.m_f = cp(CLO).m_f; } O.m_f(); } // W a longer local
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t13() { L_; CP O; O.m_f = cp(CLO).m_f; O.m_f(); } // C a shorter one
void t14() { L_; static FF s_f = cp(CLO).m_f; } // W a static one
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t15() { L_; auto l = CLO; auto k = [&] { l(); }; g_f = cp(k).m_f; } // W a closure over a closure
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t16() { L_; auto l = CLO; g_f = cp([l] { l(); }).m_f; } // W a closure copied into it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t17() { L_; for (CP P = cp(CLO); g_b;) P.m_f(); } // C
void t18() { L_; if (cp(CLO).m_n) g_i = 1; } // C
void t19() { L_; int n = cp(CLO).m_n; g_i = n; } // C a number out
void t20() { L_; g_f = cp(g_b ? FF(CLO) : FF()).m_f; } // W an arm
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t21() { L_; auto *p = new FF(cp(CLO).m_f); g_pv = p; } // W a new object of its member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t22() { L_; throw cp(CLO).m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t23() { L_; auto l = [&] { return cp(CLO); }; g_f = l; } // W the closure itself leaves
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t24() { L_; g_f = [&] { return cp(CLO); }().m_f; } // W called at once
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t25() { L_; [&] { return cp(CLO); }().m_f(); } // C called and run at once
void t26() { L_; auto l = [&](auto) { return cp(CLO); }; g_P = l(1); } // W a generic one
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t27() { L_; auto l = [&] { return cp(CLO); }; auto k = [&] { return l(); }; g_P = k(); } // W two of them
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t28() { L_; auto l = [&] { return cp(CLO); }; auto k = [&] { return l(); }; k().m_f(); } // C two of them
void t29() { L_; auto l = [&] { return g_b ? cp(CLO) : CP(); }; g_P = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t30() { L_; auto l = [&] { auto P = cp(CLO); return P; }; g_P = l(); } // W a local of it
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t31() { int L = 0; int const &r = L; g_f = cp([&] { g_i = r; }).m_f; } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP t32() { L_; auto l = [&] { return cp(CLO); }; return l(); } // W returned on
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void t33() { L_; auto l = [&]() -> CP { if (g_b) return CP(); return cp(CLO); }; auto P = l(); P.m_f(); } // C
void t34() { L_; g_P = NMib::fg_Move(cp(CLO)); } // W moved whole
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t35() { L_; CP const &P = cp(CLO); P.m_f(); } // C extended
void t36() { L_; CP const &P = cp(CLO); g_P = P; } // W extended, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t37() { static int s_L; g_f = cp([&] { ++s_L; }).m_f; } // C static
void t38() { L_; auto l = [&] { return cp(CLO); }; auto k = [&] { l().m_f(); }; g_f = k; } // W the closure that calls it leaves
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t39() { L_; auto l = [&] { return cp(CLO); }; auto k = [l] { return l(); }; g_P = k(); } // W by copy
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t40() { L_; auto l = [&] { return cp(CLO); }; auto k = [m = l] { return m(); }; g_P = k(); } // W by an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t41() { L_; auto l = [&] { return cp(CLO); }; auto k = [&] { return l(); }; g_f = k().m_f; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CWW { CW m_w; CP m_a[2]; CP *m_pp = nullptr; CWW &f_Me(); }; inline CWW g_WW; void fg_UndW(CW const &_w); struct CDer : CP { int m_z; }; inline CDer g_D; void fg_KeepW(DMibKeepsArgument CW const &_w);
// put whole into a part of a local, which then leaves
void a01() { L_; CW w; w.m_p = cp(CLO); g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a02() { L_; CW w; w.m_p = cp(CLO); g_P = w.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a03() { L_; CW w; w.m_p = cp(CLO); g_f = w.m_p.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CW a04() { L_; CW w; w.m_p = cp(CLO); return w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP a05() { L_; CW w; w.m_p = cp(CLO); return w.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void a06() { L_; CW w; w.m_p = cp(CLO); fg_UndW(w); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a07() { L_; CW w; w.m_p = cp(CLO); fg_KeepW(w); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'w' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void a08() { L_; CW w; w.m_p = cp(CLO); throw w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a09() { L_; CWW x; x.m_w.m_p = cp(CLO); g_WW = x; } // W deeper
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a10() { L_; CWW x; x.m_a[1] = cp(CLO); g_WW = x; } // W an element of a member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a11(int i) { L_; CP a[2]; a[i] = cp(CLO); g_P = a[0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a12() { L_; CW w; CP &r = w.m_p; r = cp(CLO); g_W = w; } // W by a reference to the member
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a13() { L_; CW w; CP *p = &w.m_p; *p = cp(CLO); g_W = w; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a14() { L_; CW w; w.m_p = g_b ? cp(CLO) : CP(); g_W = w; } // W an arm
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a15() { L_; CW w; w.m_p = (0, cp(CLO)); g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a16() { L_; CDer d; static_cast<CP &>(d) = cp(CLO); g_D = d; } // W its base
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a17() { L_; CW w; w.m_p.m_f = cp(CLO).m_f; g_W = w; } // W not whole
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a18() { L_; CW w; w.m_p = cp(CLO); g_f = [w] { w.m_p.m_f(); }; } // W in a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a19() { L_; CW w; [&] { w.m_p = cp(CLO); }(); g_W = w; } // W assigned in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a20() { L_; CW w; w.m_p = cp(CLO); } // C stays
void a21() { CW w; { L_; w.m_p = cp(CLO); } g_i = w.m_n; } // W outlives L
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a22() { L_; CWW x; x.f_Me().m_w.m_p = cp(CLO); g_WW = x; } // W by its own function
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a23() { L_; CWW x; *x.m_pp = cp(CLO); } // W by its pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a24() { L_; auto pw = new CW; pw->m_p = cp(CLO); g_pv = pw; } // W a new object's member
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a25() { L_; CW w; w.m_p = cp(CLO); auto v = w; g_W = v; } // W copied on
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a26() { L_; auto fT = CLO; CW w; w.m_p = cp(fT); g_W = w; } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a27() { L_; CW w; w.m_p = mv(CLO); g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a28() { L_; CP P; P.m_f = CLO; NF::TCUq<CKr> k; k = ow(P, 1); g_pK = NMib::fg_Move(k); } // W a local owner
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CHs { NF::TCUq<CKr> m_k; }; inline CHs g_Hs; void a29() { L_; CP P; P.m_f = CLO; CHs h; h.m_k = ow(P, 1); g_pK = NMib::fg_Move(h.m_k); } // W an owner in a local's member
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// the plain twins, no declared function
void p01() { L_; CP T; T.m_f = CLO; CW w; w.m_p = T; g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void p02() { L_; CW w; w.m_p.m_f = CLO; g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// new objects
void b01() { L_; new (g_pv) CP(cp(CLO)); } // W placement
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b02() { L_; new (g_pv) CP{cp(CLO)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03() { L_; new (&g_P) CP(cp(CLO)); } // W into a global
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b04() { L_; new CP(cp(CLO)); } // W the heap
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b05() { L_; auto p = new CP(cp(CLO)); g_pv = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b06() { L_; new CP[1]{cp(CLO)}; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b07() { L_; new CW{cp(CLO), 1}; } // W an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b08() { L_; new (g_pv) FF(cp(CLO).m_f); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b09() { L_; alignas(CP) unsigned char b[sizeof(CP)]; new (b) CP(cp(CLO)); } // W a placement new, not told where
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b10() { L_; new (g_pv) CP(g_b ? cp(CLO) : CP()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q01() { L_; CP T; T.m_f = CLO; new (g_pv) CP(T); } // W the plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
namespace std { struct nothrow_t {}; extern nothrow_t const nothrow; } void *operator new(decltype(sizeof(0)), std::nothrow_t const &) noexcept;
 inline CP g_a[2];
void z01() { L_; CP P; g_P = P; P = cp(CLO); } // not yet: C put in later, as without the declaration
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z02() { L_; FF f = CLO; f = cp([&] { f(); }).m_f; g_f = f; } // W back into what it refers to
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z03() { FF f; f = cp([&] { f(); }).m_f; g_f = f; } // W only itself
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z04() { FF f; f = cp([&] { f(); }).m_f; f(); } // C
void z05() { L_; new FF(cp(CLO).m_f); } // W dropped on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z06() { L_; new (std::nothrow) CP(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z07() { L_; new (std::nothrow) FF(cp(CLO).m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z08() { L_; g_pv = new (std::nothrow) CP(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z09() { L_; [&] { g_P = cp(CLO); }(); } // W whole, in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z10() { L_; [&] { throw cp(CLO); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z11() { L_; g_WW.m_w.m_p = cp(CLO); } // W a global's member
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z12() { L_; g_a[1] = cp(CLO); } // W a global's element
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z13() { L_; g_WW.m_a[0] = cp(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z14() { L_; static CP s_P; s_P = cp(CLO); } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z15() { L_; CP &r = g_P; r = cp(CLO); } // W a reference to a global
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z16(CP *_p) { L_; *_p = cp(CLO); } // W the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z17() { L_; CP P; P = cp(CLO); fg_UndP(P); } // W the whole local given on
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z18() { L_; CP P; P = cp(CLO); g_f = [P] { P.m_f(); }; } // W captured
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z19() { L_; CP P; P = cp(CLO); throw P; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z20() { L_; CP P; P = cp(CLO); CW w{P, 1}; g_W = w; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z21() { L_; CP P; P = cp(CLO); P.m_f(); } // C stays
void z22() { L_; CP P, Q; Q = P = cp(CLO); g_P = Q; } // W a chain
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void z23() { L_; CP P, Q; Q = P = cp(CLO); Q.m_f(); } // C
void z24() { L_; CP P; for (int i = 0; i < 3; ++i) { g_P = P; P = cp(CLO); } } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z25() { L_; CW w; w.m_p = cp(CLO); w.m_p.m_f(); [&] { w.m_p.m_f(); }(); } // C
struct CZ { int m_i; CP m_P; CW m_w; void z26(); void z27(); void z28(); void z29(); void z30(); };
void CZ::z26() { L_; m_w.m_p = cp(CLO); } // W a member's member
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void CZ::z27() { L_; [&] { m_P = cp(CLO); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void CZ::z28() { L_; CZ O; O.m_P = cp(CLO); g_P = O.m_P; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void CZ::z29() { cp([this] { ++m_i; }).m_f(); } // C this, run
void CZ::z30() { g_f = cp([this] { ++m_i; }).m_f; } // not yet: W this
void z31() { L_; CP P; { int M = 0; P = cp([&] { ++M; }); P.m_f(); } } // W P outlives M
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'M' ends with its scope, but what refers to it is kept here in 'P', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z32() { L_; if (g_b) throw cp(CLO); cp(CLO).m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
template <typename T> void z33() { L_; g_P = cp(CLO); } void z33u() { z33<int>(); } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void z34() { L_; return; g_P = cp(CLO); } // C unreachable
void z35() { L_; if constexpr (false) { g_P = cp(CLO); } } // C never
void z36() { L_; alignas(CP) unsigned char b[sizeof(CP)]; auto p = new (b) CP(cp(CLO)); p->m_f(); } // W a placement new, not told where
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// several results into one local: what is asked of it once is remembered by what the results refer to
void y01() { L_; CW w; w.m_p = cp(CLO); // C stays
	{ int M = 0; w.m_p = cp([&] { ++M; }); } // W it outlives the other one
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'M' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	w.m_p = cp([&] { ++L; }); w.m_p.m_f(); } // C as the first
void y02() { L_; CW u, w; u = w; // C two that are copied to each other
	w.m_p = cp(CLO); w = u; // C asked within the other
	u.m_p = cp(CLO); u.m_p.m_f(); } // C
void y03() { L_; CW u, w; u = w; // C the same, and one leaves
	w.m_p = cp(CLO); w = u; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	u.m_p = cp(CLO); g_W = u; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void y04() { CW w; int M = 0; { L_; CW v; // C
	v.m_p = cp([&] { ++L; ++M; }); // C it ends before both
	w.m_p = cp([&] { ++L; }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
