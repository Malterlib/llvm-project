// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, what a named object holds when it is given: set by its initializer or after,
// and how long that lasts. W is a defect, C is right.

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
namespace NX2 {
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T &operator * () const; T *f_Detach(); T *f_Get() const; T *m_p; };
struct CEr { alignas(8) char m_b[16]; void (*m_pf)(void *) = nullptr; void operator () () const; }; CEr er(D FF const &_f); struct CErH { CEr m_e; int m_n; }; CErH eh(D FF const &_f); inline CEr g_er; inline CErH g_eh; void fg_ErV(CEr _e);
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:180: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
struct CInfo { int m_a; int m_b; }; struct CInfoF final { int m_a; }; struct CTxt { char const *m_pT; int m_n; }; struct CDesc { CInfo m_Info; CTxt m_Txt; NMib::NStr::CStr m_Name; FF m_f; CInfo *m_pInfo; TCOwn<CInfo> m_oInfo; TCOwn<CInfoF> m_oF; int m_n; enum EK { K } m_k; NMib::NContainer::TCVector<int> m_v; NMib::NContainer::TCVector<CInfo> m_vi; NMib::NContainer::TCMap<int, NMib::NStr::CStr> m_map; }; CDesc ds(D FF const &_f);
inline CInfo g_Info; inline NMib::NStr::CStr g_Name; inline int g_n; inline NMib::NContainer::TCVector<int> g_vec; inline NMib::NContainer::TCVector<CInfo> g_vi; inline CTxt g_Txt; void fg_LogI(CInfo const &_i); void fg_LogS(NMib::NStr::CStr const &_s); void fg_LogN(int const &_n); void fg_InI(CInfo _i); void fg_LogT(CTxt const &_t); void fg_LogV(NMib::NContainer::TCVector<int> const &_v); void fg_LogVI(NMib::NContainer::TCVector<CInfo> const &_v); void fg_LogM(NMib::NContainer::TCMap<int, NMib::NStr::CStr> const &_m); void fg_LogF(CInfoF const &_f); void fg_LogP(char const *_p); struct CRes { bool m_bOk; NMib::NStr::CStr m_Error; TCOwn<CInfo> m_pOut; }; inline TCOwn<CInfo> g_oI;
void d01() { CP q; { L_; FF c; c = CLO; q = cp(c); } q.m_f(); } // W set later, a scope
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d02() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q = cp(NMib::fg_Move(c)); }; f(1); q.m_f(); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d03() { CP q; auto f = [&](int _n) { FF c = [] { }; c = [&] { ++_n; }; q = cp(c); }; f(1); q.m_f(); } // W set again
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d04() { CP q; auto f = [&](int _n) { FF c = g_b ? FF([&] { ++_n; }) : FF(); q = cp(c); }; f(1); q.m_f(); } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void d05() { CP q; auto f = [&](int _n) { auto m = [&] { return [&] { ++_n; }; }; q = cp(m()); }; f(1); q.m_f(); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void d06() { CP q; auto f = [&](int _n) { auto m = [&] { return [&] { ++_n; }; }; auto c = m(); q = cp(c); }; f(1); q.m_f(); } // W given back, named
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void d07() { CP q; auto f = [&](int _n) { CP r; r.m_f = [&] { ++_n; }; q = cp(r.m_f); }; f(1); q.m_f(); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d08() { CP q; auto f = [&](int _n) { FF c; auto &d = c; d = [&] { ++_n; }; q = cp(c); }; f(1); q.m_f(); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d09() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q = c.mp_p ? cp(c) : CP(); }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d10() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q.m_f = cp(c).m_f; }; f(1); q.m_f(); } // W a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d11() { FF q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q = cp(c).m_f; }; f(1); q(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d12() { CP q; auto f = [&](int _n) { q = cp(FF([&] { ++_n; })); }; f(1); q.m_f(); } // W made at the call
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d13() { CP q; auto f = [&](CV _v) { q = cp([p = _v.m_p] { (void)*p; }); }; f(CV()); q.m_f(); } // C a copy of a pointer
void d14() { CP q; auto f = [&](int _n) { int const *p = &_n; q = cp([p] { (void)*p; }); }; f(1); q.m_f(); } // W a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void d15() { CP q; auto f = [&](int _n) { CV v; v.m_p = &_n; q = cp([v] { (void)*v.m_p; }); }; f(1); q.m_f(); } // W a view of it
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void d16() { CP q; { L_; FF c; c = CLO; FF d = c; q = cp(d); } q.m_f(); } // W a copy of a copy
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void d17() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; FF d = c; q = cp(d); }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void d18() { CP q; auto f = [&](int _n) { q.m_f = [&] { ++_n; }; }; f(1); q.m_f(); } // W p22
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
struct CK { CK(DMibKeepsArgument CP const &_p); ~CK(); CP const *m_p; }; CP fp(); struct CKn { CKn(DMibKeepsArgument CP const &_p); CP const *m_p; void f() const; };
void k1() { CK k(fp()); (void)k; } // known, right but reported, as without the declaration (keeps a temporary) a temporary that holds nothing, kept
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
void k2() { CKn k(fp()); k.f(); } // W the same, used
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
void k3() { L_; CK k(cp(CLO)); (void)k; } // known, right but reported, as without the declaration (keeps a temporary) k29
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
void k4() { L_; CKn k(cp(CLO)); k.f(); } // W the same, used
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
void k5() { L_; CKn k(cp(CLO)); (void)k; } // known, right but reported, as without the declaration (keeps a temporary) not used, no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
}
namespace NX3 {
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T &operator * () const; T *f_Detach(); T *f_Get() const; T *m_p; };
struct CEr { alignas(8) char m_b[16]; void (*m_pf)(void *) = nullptr; void operator () () const; }; CEr er(D FF const &_f); struct CErH { CEr m_e; int m_n; }; CErH eh(D FF const &_f); inline CEr g_er; inline CErH g_eh; void fg_ErV(CEr _e);
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:180: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
struct CInfo { int m_a; int m_b; }; struct CInfoF final { int m_a; }; struct CTxt { char const *m_pT; int m_n; }; struct CDesc { CInfo m_Info; CTxt m_Txt; NMib::NStr::CStr m_Name; FF m_f; CInfo *m_pInfo; TCOwn<CInfo> m_oInfo; TCOwn<CInfoF> m_oF; int m_n; enum EK { K } m_k; NMib::NContainer::TCVector<int> m_v; NMib::NContainer::TCVector<CInfo> m_vi; NMib::NContainer::TCMap<int, NMib::NStr::CStr> m_map; }; CDesc ds(D FF const &_f);
inline CInfo g_Info; inline NMib::NStr::CStr g_Name; inline int g_n; inline NMib::NContainer::TCVector<int> g_vec; inline NMib::NContainer::TCVector<CInfo> g_vi; inline CTxt g_Txt; void fg_LogI(CInfo const &_i); void fg_LogS(NMib::NStr::CStr const &_s); void fg_LogN(int const &_n); void fg_InI(CInfo _i); void fg_LogT(CTxt const &_t); void fg_LogV(NMib::NContainer::TCVector<int> const &_v); void fg_LogVI(NMib::NContainer::TCVector<CInfo> const &_v); void fg_LogM(NMib::NContainer::TCMap<int, NMib::NStr::CStr> const &_m); void fg_LogF(CInfoF const &_f); void fg_LogP(char const *_p); struct CRes { bool m_bOk; NMib::NStr::CStr m_Error; TCOwn<CInfo> m_pOut; }; inline TCOwn<CInfo> g_oI;
void f01() { L_; FF c; c = CLO; g_f = cp(c).m_f; } // W to a global
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f02() { L_; FF c; c = CLO; g_P = cp(c); } // W whole
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP f03() { L_; FF c; c = CLO; return cp(c); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CP f04() { L_; FF c; c = CLO; auto r = cp(c); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f05() { L_; FF c; c = CLO; auto r = cp(c); g_f = r.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f06() { L_; FF c; c = CLO; fg_Val(cp(c)); } // W given
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f07() { CP q; { L_; FF c; c = CLO; auto r = cp(c); q = r; } q.m_f(); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f08() { CP q; { L_; FF c; c = CLO; q.m_f = cp(c).m_f; } q.m_f(); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f09() { CP q; { L_; FF c; c = CLO; q = CP(cp(c)); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f10() { CP q; { L_; FF c = CLO; q = cp(c); } q.m_f(); } // W initialized: the twin
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void f11() { CP q; { L_; FF c = CLO; q.m_f = cp(c).m_f; } q.m_f(); } // W the twin
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f12() { CP q; { L_; FF c; c = CLO; q.m_f = c; } q.m_f(); } // W no result at all: the plain copy
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f13() { CW w; { L_; FF c; c = CLO; w.m_p = cp(c); } w.m_p.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f14() { VP q; { L_; FF c; c = CLO; q.f_Insert(cp(c)); } } // W a container around
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f15() { FF const *p; CP q; { L_; FF c; c = CLO; q = mv(NMib::fg_Move(c)); } q.m_f(); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f16() { L_; FF c; c = CLO; auto r = cp(c); r.m_f(); } // C stays
void f17() { NF::TCUq<CKr> q; { L_; CP c; c.m_f = CLO; q = ow(c, 1); } } // W an owner of one
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f18() { L_; CP c; c.m_f = CLO; g_pK = ow(c, 1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CK { CK(DMibKeepsArgument CP const &_p); ~CK(); CP const *m_p; };
void k3() { L_; CK k(cp(CLO)); (void)k; } // known, right but reported, as without the declaration (keeps a temporary) k29
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
void k6() { L_; CP r = cp(CLO); CK k(r); (void)k; } // C the same, named
}
namespace NX7 {
// what the named object holds when it is copied into the result, and captured by copy
void h01() { CP q; { L_; FF c; c = CLO; q = cp([c] { c(); }); } q.m_f(); } // W captured by copy, set later
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h02() { CP q; { L_; FF c = CLO; q = cp([c] { c(); }); } q.m_f(); } // W the twin
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void h03() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q = cp([c] { c(); }); }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void h04() { CP q; { L_; int *p; p = &L; q = cp([p] { ++*p; }); } q.m_f(); } // W a pointer set later
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void h05() { CP q; auto f = [&](int _n) { int *p; p = &_n; q = cp([p] { ++*p; }); }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void h06() { CP q; { L_; CV v; v.m_p = &L; q = cp([v] { g_i = *v.m_p; }); } q.m_f(); } // W a view by a member
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void h07() { CP q; auto f = [&](int _n) { CV v; v.m_p = &_n; q = cp([w = v] { g_i = *w.m_p; }); }; f(1); q.m_f(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void h08() { CP q; { L_; FF c; [&] { c = CLO; }(); q = cp(c); } q.m_f(); } // W set by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h09() { CP q; { L_; FF c; auto s = [](FF &_o, FF const &_g) { _o = _g; }; s(c, CLO); q = cp(c); } q.m_f(); } // W by its parameter
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void fg_Set(FF &_o); void h10() { CP q; { FF c; fg_Set(c); q = cp(c); } q.m_f(); } // C (open) set by a call
void h11() { CP q; { L_; FF a[2]; a[1] = CLO; q = cp(a[1]); } q.m_f(); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h12() { CP q; { L_; FF c; FF *p = &c; *p = CLO; q = cp(c); } q.m_f(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h13() { CP q; { L_; FF c = CLO; auto &d = c; q = cp(d); } q.m_f(); } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void h14() { CP q; { L_; FF c; c = CLO; auto const &d = c; q = cp(d); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h15() { CP q; { L_; FF c = {CLO}; q = cp(c); } q.m_f(); } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void h16() { CP q; { L_; auto c = g_b ? FF(CLO) : FF(); q = cp(c); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void h17() { CP q; { L_; auto [c, n] = CP{CLO, 1}; q = cp(c); } q.m_f(); } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void h18() { CP q; { L_; int &r = L; q = cp([&] { ++r; }); } q.m_f(); } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h19() { CP q; { L_; int a[2]{}; int &r = a[1]; q = cp([&] { r = L; }); } q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'a' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:61: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// right: what it holds lasts as long
void i01() { L_; CP q; { FF c = CLO; q = cp(c); } q.m_f(); } // C only c ends
void i02() { L_; CP q; { auto c = CLO; q = cp(c); } q.m_f(); } // C
void i03() { L_; CP q; { FF c = CLO; c(); q = cp(c); } q.m_f(); } // C called too
void i04() { L_; CP q; { FF c = CLO; auto g = [&] { c(); }; g(); q = cp(c); } q.m_f(); } // C captured too
void i05() { CP q; { FF c = [] { }; q = cp(c); } q.m_f(); } // C nothing in it
void i06() { CP q; { FF c = &fg_Static; q = cp(c); } q.m_f(); } // C
void i07() { CP q; { FF c; q = cp(c); } q.m_f(); } // C empty
void i08() { L_; CP q; { int &r = L; q = cp([&] { ++r; }); } q.m_f(); } // C the reference ends, not what it refers to
void i09() { CP q; { int &r = g_i; q = cp([&] { ++r; }); } q.m_f(); } // C a global's
void i10() { L_; CP q; { int *p = &L; q = cp([p] { ++*p; }); } q.m_f(); } // C
void i11() { L_; CP q; { FF c = CLO; q = cp([c] { c(); }); } q.m_f(); } // C
void i12() { L_; CP q; { FF c; c = CLO; q = cp(c); } q.m_f(); } // known, right but reported, as without the declaration (set later) set later: not told
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void i13(FF _c) { CP q; q = cp(_c); q.m_f(); } // C a parameter
void i14() { L_; FF c; c = CLO; CP q; q = cp(c); q.m_f(); } // C q ends first
void i15() { L_; CP q; { FF c = CLO; q = mv(NMib::fg_Move(c)); } q.m_f(); } // not yet: C moved
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void i16() { CP q; { int n = 1; q = cp([n] { g_i = n; }); } q.m_f(); } // C a number
// named, and what the result is
struct CBs { virtual ~CBs(); virtual void f_Run() const; }; template <typename T> struct TCOw { TCOw(); TCOw(TCOw &&); TCOw &operator = (TCOw &&); ~TCOw(); explicit TCOw(DMibKeepsArgument T *_p); T *m_p; }; TCOw<CBs> mo(D FF const &_f); inline TCOw<CBs> g_oB; void fg_OwB(TCOw<CBs> _p); struct CRo { TCOw<CBs> m_o; int m_n; }; CRo mro(D FF const &_f);
void j01() { L_; FF c = CLO; fg_OwB(mo(c)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j02() { L_; FF c; c = CLO; fg_OwB(mo(c)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j03() { L_; FF c; c = CLO; g_oB = NMib::fg_Move(mro(c).m_o); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j04() { L_; FF c = CLO; auto r = mro(c); g_oB = NMib::fg_Move(r.m_o); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j05() { L_; CP c; c.m_f = CLO; fg_OwB(mo(c.m_f)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j06() { L_; auto c = CLO; g_oB = NMib::fg_Move(mro(c).m_o); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j07() { L_; FF c; c = CLO; mo(c).m_p->f_Run(); } // C
void j08() { L_; CP w, v; v = w = cp(CLO); v.m_f(); v = w = cp(CLO); g_P = v; } // W copied on twice, then out
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:76: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void j09() { L_; CP w, v; v = w = cp(CLO); v.m_f(); v = w = cp(CLO); w.m_f(); } // C copied on twice
void j10() { L_; CP w; w = cp(CLO); g_P = w; w = cp(CLO); w.m_f(); } // W out between the two; the second closure is right: not yet
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j11() { L_; CP w, v; w = v = cp([] { }); v = w; v = cp(CLO); w = cp(CLO); } // C copied into each other, the second also asked as a copy of the first; the first closure is right too: not yet
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void j12() { L_; CP w, v, u; v = w = cp(CLO); u = v; v = w = cp(CLO); v.m_f(); u.m_f(); } // C a copy of a copy
void j13() { L_; CP w, v, u; v = w = cp(CLO); u = v; v = w = cp(CLO); g_f = u.m_f; } // W a copy of a copy, a member out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
