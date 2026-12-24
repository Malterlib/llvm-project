// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, ordinary uses of such a result, and what to declare instead. W is a defect, C is right.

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
namespace NX1 {
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T &operator * () const; T *f_Detach(); T *f_Get() const; T *m_p; };
struct CEr { alignas(8) char m_b[16]; void (*m_pf)(void *) = nullptr; void operator () () const; }; CEr er(D FF const &_f); struct CErH { CEr m_e; int m_n; }; CErH eh(D FF const &_f); inline CEr g_er; inline CErH g_eh; void fg_ErV(CEr _e);
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:180: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
struct CInfo { int m_a; int m_b; }; struct CInfoF final { int m_a; }; struct CTxt { char const *m_pT; int m_n; }; struct CDesc { CInfo m_Info; CTxt m_Txt; NMib::NStr::CStr m_Name; FF m_f; CInfo *m_pInfo; TCOwn<CInfo> m_oInfo; TCOwn<CInfoF> m_oF; int m_n; enum EK { K } m_k; NMib::NContainer::TCVector<int> m_v; NMib::NContainer::TCVector<CInfo> m_vi; NMib::NContainer::TCMap<int, NMib::NStr::CStr> m_map; }; CDesc ds(D FF const &_f);
inline CInfo g_Info; inline NMib::NStr::CStr g_Name; inline int g_n; inline NMib::NContainer::TCVector<int> g_vec; inline NMib::NContainer::TCVector<CInfo> g_vi; inline CTxt g_Txt; void fg_LogI(CInfo const &_i); void fg_LogS(NMib::NStr::CStr const &_s); void fg_LogN(int const &_n); void fg_InI(CInfo _i); void fg_LogT(CTxt const &_t); void fg_LogV(NMib::NContainer::TCVector<int> const &_v); void fg_LogVI(NMib::NContainer::TCVector<CInfo> const &_v); void fg_LogM(NMib::NContainer::TCMap<int, NMib::NStr::CStr> const &_m); void fg_LogF(CInfoF const &_f); void fg_LogP(char const *_p); struct CRes { bool m_bOk; NMib::NStr::CStr m_Error; TCOwn<CInfo> m_pOut; }; inline TCOwn<CInfo> g_oI;
void e01() { L_; g_er = er(CLO); } // W erased in its own bytes, whole
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e02() { L_; g_er = eh(CLO).m_e; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e03() { L_; auto r = eh(CLO); g_er = r.m_e; } // W of a named one
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void e04() { L_; auto r = er(CLO); g_er = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CEr e05() { L_; return er(CLO); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
CEr e06() { L_; auto r = er(CLO); return r; } // W returned by name
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void e07() { L_; fg_ErV(er(CLO)); } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e08() { CEr q; { L_; q = er(CLO); } q(); } // W a local around
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e09() { L_; auto r = er(CLO); r(); } // C stays
void e10() { L_; fg_ErV(eh(CLO).m_e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void s00() { L_; g_Info = ds(CLO).m_Info; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void r00() { L_; auto r = ds(CLO); g_Info = r.m_Info; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s01() { L_; g_Name = ds(CLO).m_Name; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void r01() { L_; auto r = ds(CLO); g_Name = r.m_Name; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s02() { L_; g_n = ds(CLO).m_n; } // C
void r02() { L_; auto r = ds(CLO); g_n = r.m_n; r.m_f(); } // C named
void s03() { L_; g_vec = ds(CLO).m_v; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void r03() { L_; auto r = ds(CLO); g_vec = r.m_v; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s04() { L_; g_vi = ds(CLO).m_vi; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void r04() { L_; auto r = ds(CLO); g_vi = r.m_vi; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s05() { L_; g_Txt = ds(CLO).m_Txt; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void r05() { L_; auto r = ds(CLO); g_Txt = r.m_Txt; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s06() { L_; fg_LogI(ds(CLO).m_Info); } // C
void r06() { L_; auto r = ds(CLO); fg_LogI(r.m_Info); r.m_f(); } // C named
void s07() { L_; fg_LogS(ds(CLO).m_Name); } // C
void r07() { L_; auto r = ds(CLO); fg_LogS(r.m_Name); r.m_f(); } // C named
void s08() { L_; fg_LogN(ds(CLO).m_n); } // C
void r08() { L_; auto r = ds(CLO); fg_LogN(r.m_n); r.m_f(); } // C named
void s09() { L_; fg_InI(ds(CLO).m_Info); } // C
void r09() { L_; auto r = ds(CLO); fg_InI(r.m_Info); r.m_f(); } // C named
void s10() { L_; fg_LogT(ds(CLO).m_Txt); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void r10() { L_; auto r = ds(CLO); fg_LogT(r.m_Txt); r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void s11() { L_; fg_LogV(ds(CLO).m_v); } // C
void r11() { L_; auto r = ds(CLO); fg_LogV(r.m_v); r.m_f(); } // C named
void s12() { L_; fg_LogVI(ds(CLO).m_vi); } // C
void r12() { L_; auto r = ds(CLO); fg_LogVI(r.m_vi); r.m_f(); } // C named
void s13() { L_; fg_LogM(ds(CLO).m_map); } // C
void r13() { L_; auto r = ds(CLO); fg_LogM(r.m_map); r.m_f(); } // C named
void s14() { L_; fg_LogF(*ds(CLO).m_oF); } // C
void r14() { L_; auto r = ds(CLO); fg_LogF(*r.m_oF); r.m_f(); } // C named
void s15() { L_; fg_LogP(ds(CLO).m_Txt.m_pT); } // C
void r15() { L_; auto r = ds(CLO); fg_LogP(r.m_Txt.m_pT); r.m_f(); } // C named
void s16() { L_; g_oI = NMib::fg_Move(ds(CLO).m_oInfo); } // W (open) an owner of a plain struct
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void r16() { L_; auto r = ds(CLO); g_oI = NMib::fg_Move(r.m_oInfo); r.m_f(); } // W (open) an owner of a plain struct named
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void s17() { L_; g_Info = *ds(CLO).m_pInfo; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void r17() { L_; auto r = ds(CLO); g_Info = *r.m_pInfo; r.m_f(); } // not yet: C named
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void s18() { L_; fg_LogI(*ds(CLO).m_oInfo); } // C
void r18() { L_; auto r = ds(CLO); fg_LogI(*r.m_oInfo); r.m_f(); } // C named
void b01() { CP q; auto f = [&](CV _v) { auto [a, b] = _v; q = cp([&] { (void)++a; }); }; f(CV()); q.m_f(); } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '[a, b]' ends with its scope, but what refers to it is kept here in 'q', which is declared in a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: '[a, b]' ends with its scope, but a view of it (its address, a reference to it or to a part of {{.*}}
void b02() { CP q; auto f = [&](int _n) { auto c = [&] { ++_n; }; q = cp(NMib::fg_Move(c)); }; f(1); q.m_f(); } // W a moved closure
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void b03() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q = cp(c); }; f(1); q.m_f(); } // W a function object set later
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void b04() { CP q; auto f = [&](int _n) { auto c = [&] { ++_n; }; auto d = [&] { }; q = g_b ? cp(c) : cp(d); }; f(1); q.m_f(); } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void b05() { CP q; { L_; auto &r = L; q = cp([&] { ++r; }); } q.m_f(); } // W by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b06() { CP q; { L_; auto p = &L; q = cp([=] { ++*p; }); } q.m_f(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void b07() { CP q; { L_; FF c = CLO; q = cp([c] { c(); }); } q.m_f(); } // W a copy that refers
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b08() { CP q; { L_; q = cp([&x = L] { ++x; }); } q.m_f(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b09() { auto f = [&](int _n) { g_f = [h = cp([&] { ++_n; })] { h.m_f(); }; }; f(1); g_f(); } // W an init capture that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void b10() { auto f = [&](int _n) { auto g = [h = cp([&] { ++_n; }).m_f] { h(); }; g(); }; f(1); } // C stays
void b11() { auto f = [&](int _n) { auto g = [h = cp([&] { ++_n; }).m_f] { h(); }; g_f = g; }; f(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void b12() { CP q; auto f = [&](int _n) { auto g = [&] { q = cp([&] { ++_n; }); }; g(); }; f(1); q.m_f(); } // W a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void b13() { CP q; auto f = [&](int _n) { static CP s; s = cp([&] { ++_n; }); q = s; }; f(1); q.m_f(); } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:83: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void b14() { auto f = [&](int _n) { CP q; q = cp([&] { ++_n; }); q.m_f(); }; f(1); } // C
void b15() { auto f = [&](int _n, CP _q) { _q = cp([&] { ++_n; }); _q.m_f(); }; f(1, CP()); } // C (open) two parameters
void b16() { auto f = [&](int _n) { [&](CP _q) { _q = cp([&] { ++_n; }); _q.m_f(); }(CP()); }; f(1); } // C a parameter of one in it
void b17() { CP q; { int a[2]{}; q = cp([&] { ++a[0]; }); } q.m_f(); } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NX4 {
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T &operator * () const; T *f_Detach(); T *f_Get() const; T *m_p; };
struct CEr { alignas(8) char m_b[16]; void (*m_pf)(void *) = nullptr; void operator () () const; }; CEr er(D FF const &_f); struct CErH { CEr m_e; int m_n; }; CErH eh(D FF const &_f); inline CEr g_er; inline CErH g_eh; void fg_ErV(CEr _e);
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:180: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
struct CInfo { int m_a; int m_b; }; struct CInfoF final { int m_a; }; struct CTxt { char const *m_pT; int m_n; }; struct CDesc { CInfo m_Info; CTxt m_Txt; NMib::NStr::CStr m_Name; FF m_f; CInfo *m_pInfo; TCOwn<CInfo> m_oInfo; TCOwn<CInfoF> m_oF; int m_n; enum EK { K } m_k; NMib::NContainer::TCVector<int> m_v; NMib::NContainer::TCVector<CInfo> m_vi; NMib::NContainer::TCMap<int, NMib::NStr::CStr> m_map; }; CDesc ds(D FF const &_f);
inline CInfo g_Info; inline NMib::NStr::CStr g_Name; inline int g_n; inline NMib::NContainer::TCVector<int> g_vec; inline NMib::NContainer::TCVector<CInfo> g_vi; inline CTxt g_Txt; void fg_LogI(CInfo const &_i); void fg_LogS(NMib::NStr::CStr const &_s); void fg_LogN(int const &_n); void fg_InI(CInfo _i); void fg_LogT(CTxt const &_t); void fg_LogV(NMib::NContainer::TCVector<int> const &_v); void fg_LogVI(NMib::NContainer::TCVector<CInfo> const &_v); void fg_LogM(NMib::NContainer::TCMap<int, NMib::NStr::CStr> const &_m); void fg_LogF(CInfoF const &_f); void fg_LogP(char const *_p); struct CRes { bool m_bOk; NMib::NStr::CStr m_Error; TCOwn<CInfo> m_pOut; }; inline TCOwn<CInfo> g_oI;
void g01() { FF q; { L_; FF c; c = CLO; q = c; } q(); } // W plain twin of d01
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void g02() { CP q; { L_; FF c; c = CLO; CP r; r.m_f = c; q = r; } q.m_f(); } // W the plain copy by hand
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g03() { CP q; auto f = [&](int _n) { FF c; c = [&] { ++_n; }; q.m_f = c; }; f(1); q.m_f(); } // W plain twin of d10
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void g04() { CP q; auto f = [&](int _n) { FF c = [&] { ++_n; }; q.m_f = c; }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void g05() { CP q; auto f = [&](int _n) { FF c = [&] { ++_n; }; q.m_f = cp(c).m_f; }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void g06() { CP q; auto f = [&](int _n) { FF c = [&] { ++_n; }; q = cp(c); }; f(1); q.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
void g07() { CP q; { L_; auto l = [&] { FF c; c = [&] { ++L; }; q.m_f = cp(c).m_f; }; l(); } q.m_f(); } // W a local, not a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
#define KA DMibKeepsArgument
#ifndef RP
#define RP DMibReturnsPart()
#endif
CV w1(RP int &_r) { return CV{&_r}; } // W (open) a part, by value
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'w1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns he{{.*}}
CV w2(KA int &_r) { return CV{&_r}; } // C kept
CV w3(int &_r) { return CV{&_r}; } // not yet: W nothing said
CV w4(D CV const &_v, KA int &_r) { CV R = _v; R.m_q = &_r; return R; } // C beside a copied one
CV w5(D CV const &_v, RP int &_r) { CV R = _v; R.m_q = &_r; return R; } // W (open) the same
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'w5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns he{{.*}}
CV w6(D CV const &_v, int &_r) { CV R = _v; R.m_q = &_r; return R; } // W nothing said: its advice
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV w7(KA int const &_r) { return CV{&_r}; } // C to const
CV w8(int const &_r) { return CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but wh{{.*}}
struct CO { int m_V = 0; CV f1() { return CV{&m_V}; } // C (open) nothing said
	RP CV f2() { return CV{&m_V}; } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns he{{.*}}
	KA CV f3() { return CV{&m_V}; } // C (open)
	CV f4(D CV const &_v) { CV R = _v; R.m_q = &m_V; return R; } }; // W (open) its advice
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
void u1() { L_; g_v = w1(L); } // W a caller of w1
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u2() { L_; g_v = w2(L); } // W a caller of w2
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u7() { L_; g_v = w7(L); } // W a caller of w7
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u4() { L_; g_v = w4(CV(), L); } // W a caller of w4
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u5() { L_; g_v = w5(CV(), L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void u9() { L_; CV v = w2(L); (void)*v.m_p; } // not yet: C stays
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void uf1() { CO o; g_v = o.f1(); } // not yet: W
void uf2() { CO o; g_v = o.f2(); } // not yet: W
void uf3() { CO o; g_v = o.f3(); } // not yet: W
}
