// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, views, the order in which they are given, and the body. W is a defect, C is right.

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
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
namespace NView {
// D. views (the solver's side): what the argument holds, however it got there and however it is given
struct CIn { CV m_v; CV m_a[2]; }; struct CPt { CV *m_p = nullptr; }; struct CDer : CV { int m_n = 0; };
CV cv(D CV const &_v); CV cv2(int _n, D CV const &_v, D CV const &_w); CV cby(D CV _v); CV crr(D CV &&_v); CV cptr(D CV const *_p); CV cch(D CV &_v); CV *cnew(D CV const &_v); CV &cref(D CV const &_v); CIn cin(D CIn const &_v); CPt cpt(D CPt const &_v); int const *cnum(D CV const &_v);
struct CO { CV f(D CV const &_v) const; static CV fs(D CV const &_v); CV operator () (D CV const &_v) const; CV operator [] (D CV const &_v); virtual CV fv(D CV const &_v); }; CV operator + (D CV const &_a, D CV const &_b); template <typename T> T ctm(D T const &_v); inline CO g_O; inline CV *g_pcV; inline CIn g_In; inline CPt g_Pt; inline int const *g_pi;
void v01() { L_; CV v{&L}; g_v = cv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v02() { L_; CIn v; v.m_v.m_p = &L; g_In = cin(v); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v03() { L_; CIn v; v.m_a[1].m_q = &L; g_In = cin(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v04() { L_; CIn v; v.m_a[g_i].m_q = &L; g_v = cv(v.m_a[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v05() { L_; CV v{&L}; g_v = cv2(1, CV(), v); } // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v06() { L_; CV v{&L}; g_v = cby(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v07() { L_; g_v = crr(CV{&L}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v08() { L_; CV v{&L}; g_v = crr(NMib::fg_Move(v)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v09() { L_; CV v{&L}; g_v = cptr(&v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v10() { L_; CV v{&L}; CV const *p = &v; g_v = cptr(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v11() { L_; CV v{&L}; g_v = cch(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v12() { L_; CV v{&L}; g_pcV = cnew(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void v13() { L_; CV v{&L}; g_v = *cnew(v); } // not yet: W
void v14() { L_; CV v{&L}; g_pcV = &cref(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void v15() { L_; CV v{&L}; g_v = cref(v); } // not yet: W
void v16() { L_; CV v{&L}; g_v = g_O.f(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v17() { L_; CV v{&L}; g_v = CO::fs(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v18() { L_; CV v{&L}; g_v = g_O(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v19() { L_; CV v{&L}; g_v = g_O[v]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v20() { L_; CV v{&L}; g_v = g_O.fv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v21() { L_; CV v{&L}; g_v = v + CV(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v22() { L_; CV v{&L}; g_v = CV() + v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v23() { L_; CV v{&L}; g_v = ctm(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v24() { L_; CV v{&L}; CV (*pF)(CV const &) = &cv; g_v = pF(v); } // W (open) lost at the conversion, reported there
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'cv' is declared DMibResultHoldsCopyOfArgument, which its callers rely on, but it is converted {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v25() { L_; CV v{&L}; g_v = cv(cv(v)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v26() { L_; CV v{&L}; CV r = cv(v); g_v = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v27() { L_; CV v{&L}; g_v.m_p = cv(v).m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v28() { L_; CV v{&L}; auto r = cv(v); g_pi = r.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v29() { L_; CV v{&L}; g_pi = cnum(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void v30() { L_; CV u{&L}; CPt v{&u}; g_Pt = cpt(v); } // W the pointee's
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'u' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v31() { L_; CV v{&L}; g_v = cv(g_b ? v : g_v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CV v32() { L_; CV v{&L}; return cv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CV v33() { L_; CV v{&L}; CV r; r = cv(v); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void v34() { CV r; { L_; CV v{&L}; r = cv(v); } g_i = *r.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what refers to it is kept here in 'r', which is declared in a scop{{.*}}
void v35() { L_; CV v{&L}; [&] { g_v = cv(v); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v36() { L_; CV v{&L}; g_v = [&] { return cv(v); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v37() { L_; CDer v; v.m_p = &L; g_v = cv(v); } // not yet: W a base of it
void v38() { L_; CV v{&g_i}; g_v = cv(v); v.m_p = &L; g_i = *v.m_p; } // not yet: C after the call
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v39() { CV v{&g_i}; g_v = cv(v); g_pcV = nullptr; } // C
void v40() { L_; CV v{&L}; auto r = cv(v); g_i = *r.m_p; } // C
void v41() { CV v{&g_i}; g_v = *cptr(&v).m_p ? cv(v) : CV(); } // C
void v42(CV const &_v) { g_v = cv(_v); } // C (open) a parameter's content (7.2.1d)
void v43() { L_; CV v{&L}; g_v = CV(cv(v)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v44() { L_; CV v{&L}; CV a[2] = {cv(v)}; g_v = a[0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void v45() { L_; CV v{&L}; NMib::NContainer::TCVector<CV> a; a.f_Insert(cv(v)); static NMib::NContainer::TCVector<CV> s; s = a; } // not yet: W
void v46() { L_; CV v{&L}; new ((void *)&g_v) CV(cv(v)); } // not yet: W
void v47() { L_; CV v{&L}; throw cv(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
}
namespace NTwin {
struct CDer : CV { int m_n = 0; }; CV cv(D CV const &_v); CV *cnew(D CV const &_v); CV *cn2(D CV const &_v, int &_r); CV *cn3(CV const &_v, int &_r); inline CV *g_pcV;
void t01() { L_; CDer v; v.m_p = &L; g_v = v; } // not yet: W the direct twin of v37
void t02() { L_; CDer v; v.m_p = &L; g_v = static_cast<CV const &>(v); } // not yet: W
void t03() { L_; CV v{&g_i}; g_v = v; v.m_p = &L; g_i = *v.m_p; } // not yet: C the direct twin of v38
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t04() { L_; CV v{&g_i}; CV r = v; g_v = r; v.m_p = &L; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t05() { L_; CV v{&g_i}; CV r = cv(v); g_v = r; v.m_p = &L; } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t06() { CV v{&g_i}; g_v = cv(v); { L_; v.m_p = &L; g_i = *v.m_p; } } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scop{{.*}}
void t07() { L_; g_pcV = cn2(CV(), L); } // not yet: W, as without the declaration
void t08() { L_; g_pcV = cn3(CV(), L); } // not yet: W, as without the declaration
void t09() { L_; CV v{&L}; CV *p = &v; g_v = *p; } // W the twin of v13
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t10() { L_; FF f; g_P = cp(f); f = CLO; f(); } // not yet: C the function object is filled after
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t11() { L_; FF f; g_f = f; f = CLO; f(); } // not yet: C its twin
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t12() { L_; for (int i = 0; i < 2; ++i) { FF f; if (i) f = CLO; g_P = cp(f); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t13() { FF f; for (int i = 0; i < 2; ++i) { g_P = cp(f); L_; f = CLO; f(); } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t14() { L_; CW w; g_b ? w.m_p = cp(CLO) : w.m_p; if (g_b) g_W = w; w = CW(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t15() { L_; CP w; g_P = w; w = cp(CLO); w.m_f(); } // not yet: C before it is given
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t16() { L_; CP w; w = cp([] { }); g_P = w; w = cp(CLO); w.m_f(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t17() { CP w; for (int i = 0; i < 2; ++i) { g_P = w; L_; w = cp(CLO); w.m_f(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'L' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t18() { L_; CP w, v; w = cp(CLO); v = w; w = cp([] { }); g_P = v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t19() { L_; CP w, v; v = w; g_P = v; w = cp(CLO); w.m_f(); } // not yet: C
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t20() { L_; CP w, v; w = v = cp(CLO); w.m_f(); g_P = v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t21() { L_; CP w, v, u; w = cp(CLO); v = w; u = v; g_P = u; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t22() { CP u; { L_; CP w, v; w = cp(CLO); v = w; u = v; } u.m_f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what refers to it is kept here in 'u', which is declared in a scop{{.*}}
void t23() { L_; CP w; CP *p = &w; w = cp(CLO); g_P = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void t24() { L_; CP w; auto f = [&] { g_P = w; }; w = cp(CLO); f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t25() { L_; CP w; auto f = [&] { g_P = w; }; f(); w = cp(CLO); w.m_f(); } // W (open) false is allowed
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t26() { L_; CW w; w.m_p = cp(CLO); CW *p = &w; CW **pp = &p; g_W = **pp; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t27() { L_; int M = 0; CP w; w = cp([&] { ++L; }); w.m_f(); { int K = 0; w = cp([&] { ++K; }); } w.m_f(); } // W the second only
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'K' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'K' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void t28() { L_; CP w; w = cp(CLO); int K = 0; CP v; v = cp([&] { ++L; ++K; }); v.m_f(); w = v; w.m_f(); } // W (open) ends: K before w: W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'K' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NBody {
#define RP DMibReturnsPart()
// E. the body: something else in the result
CV e01(D CV const &_v, int &_r) { return CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e02(D CV const &_v, int &_r) { CV r{&_r}; return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e03(D CV const &_v, int &_r) { CV r; r.m_p = &_r; return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e04(D CV const &_v, int &_r) { CV r = _v; r.m_q = &_r; return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e05(D CV const &_v, int &_r) { return g_b ? _v : CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e06(D CV const &_v, int &_r) { return [&] { return CV{&_r}; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e07(D CV const &_v, int &_r) { CV r; [&] { r.m_p = &_r; }(); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e08(D CV const &_v, int &_r) { CV r; CV *p = &r; p->m_p = &_r; return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV *e09(D CV const &_v, int &_r) { return new CV{&_r}; } // not yet: W
CV *e10(D CV const &_v, int &_r) { auto *p = new CV; p->m_p = &_r; return p; } // not yet: W
CV e11(D CV const &_v, int *_p) { CV r; r.m_p = _p; return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e12(D CV const &_v, int *_p) { return CV{_p + 1}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e13(D CV const &_v, CV _w) { return _w; } // W a view of what the caller gave
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e14(D CV const &_v, CV const &_w) { return _w; } // C (open) a value copied (hC3's kind)
CV e15(D CV const &_v, CD2 &_d) { return CV{&_d.m_V}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e16(D CV const &_v, CD2 &_d) { return CV{_d.m_p}; } // W (open) hC3's kind
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CP e17(D FF const &_f, int &_r) { CP r; r.m_f = [&_r] { ++_r; }; return r; } // not yet: W
CP e18(D FF const &_f, int &_r) { return cp([&_r] { ++_r; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV idv(RP int &_r); CV e19(D CV const &_v, int &_r) { return idv(_r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e20(D CV const &_v, RP int &_r) { return CV{&_r}; } // not yet: C declared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'e20' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
CV e21(D CV const &_v, D CV const &_w) { return g_b ? _v : _w; } // C
CV e22(D CV const &_v) { return CV{&g_i}; } // C a global
CV e23(D CV const &_v, int _n) { return CV{&_n}; } // W a parameter by value
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
struct CMm { int m_V = 0; int *m_pV = nullptr; CV m_v; CV f1(D CV const &_v) { return CV{&m_V}; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
struct CMn { int m_V = 0; CV f1(D CV const &_v) { CV r; r.m_p = &m_V; return r; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
struct CMo { int m_V = 0; CV f1(D CV const &_v) const { return CV{&m_V}; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
struct CMp { CV m_v; CV f1(D CV const &_v) const { return m_v; } }; // C (open) a value of the object's
struct CMq { int m_V = 0; RP CV f1(D CV const &_v) { return CV{&m_V}; } }; // not yet: C declared
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'f1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns he{{.*}}
CV e24(D CV const &_v) { return CV{_v.m_p}; } // C
CV e25(D CD2 const &_d) { return CV{&_d.m_V}; } // W a view of the argument
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_d' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CV e26(D CD2 &_d) { return CV{&_d.m_V}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_d' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CV e27(D CD2 _d) { return CV{&_d.m_V}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_d' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
CV e28(D CV const &_v, int &_r) { static int *s; s = &_r; return _v; } // C (open) kept elsewhere: 13.1.3
void hh(int &_r, RP CV &_o); CV e29(D CV const &_v, int &_r) { CV r; auto l = [&](CV &_o) { _o.m_p = &_r; }; l(r); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_o' is declared to be what 'hh' returns a part of (DMibReturnsPart), but 'hh' returns 'void', {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:123: warning: '_v' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but the result r{{.*}}
CV e30(D CV const &_v, int const &_r) { return CV{&_r}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but wh{{.*}}
// F. callers of the undeclared others
CV x1(D CV const &_v, CV const &_w); CV x2(CV const &_v, CV const &_w); CV x3(D CV const &_v, CV &_w); CV x4(CV const &_v, CV &_w); CV x5(D CV const &_v, CV _w); CV x6(CV const &_v, CV _w); CV x7(D CV const &_v, CV *_w); CV x8(CV const &_v, CV *_w); CV x9(D CV const &_v, int const *_w); CV xa(CV const &_v, int const *_w);
void f01() { L_; CV w{&L}; g_v = x1(CV(), w); } // C (open) = f02
void f02() { L_; CV w{&L}; g_v = x2(CV(), w); } // C (open)
void f03() { L_; CV w{&L}; g_v = x3(CV(), w); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'w' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void f04() { L_; CV w{&L}; g_v = x4(CV(), w); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'w' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void f05() { L_; CV w{&L}; g_v = x5(CV(), w); } // not yet: W
void f06() { L_; CV w{&L}; g_v = x6(CV(), w); } // not yet: W
void f07() { L_; CV w{&L}; g_v = x7(CV(), &w); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'w' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void f08() { L_; CV w{&L}; g_v = x8(CV(), &w); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'w' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void f09() { L_; g_v = x9(CV(), &L); } // C (open) = f10
void f10() { L_; g_v = xa(CV(), &L); } // C (open)
void f11() { L_; g_v = e16(CV(), *new CD2{0, {}, &L}); } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void f12() { L_; CD2 d; d.m_p = &L; g_v = e16(CV(), d); } // not yet: W
void f13() { L_; CD2 d; d.m_v.m_p = &L; g_v = e16(CV(), d); } // not yet: W
void f14() { L_; CV w{&L}; g_v = e14(CV(), w); } // C (open) a body here
CV u14(CV const &_v, CV const &_w) { return _w; } // C (open)
void f15() { L_; CV w{&L}; g_v = u14(CV(), w); } // C (open)
void f16() { CMp m; { L_; m.m_v.m_p = &L; g_v = m.f1(CV()); m.m_v = CV(); } } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what refers to it is kept here in 'm', which is declared in a scop{{.*}}
}
