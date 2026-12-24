// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, what the type of the result, or of a part of it, says it is: an interface,
// an owner of a base or a pointer to one can hold it (the stub CStr of the tests is no listed string). W is a defect, C is right.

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
using NMib::NStr::CStr;
#define HC D
namespace NType {
// B. what the result is: a type that says nothing of what it holds
struct CBase { virtual ~CBase(); virtual void f_Run() const; int m_n = 0; };
struct COpaque; struct CImp : CBase { FF m_f; };
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T *m_p; };
struct CHandle { unsigned long m_h = 0; ~CHandle(); }; struct CPimpl { ~CPimpl(); COpaque *m_p = nullptr; }; struct CVoid { ~CVoid(); void *m_p = nullptr; };
struct CPriv { ~CPriv(); void f() const; private: CBase *mp_p = nullptr; };
TCOwn<CBase> mb(D FF const &_f); CBase *mr(D FF const &_f); CBase &mref(D FF const &_f); COpaque *mo(D FF const &_f); void *mvd(D FF const &_f); CHandle mh(D FF const &_f); CPimpl mi(D FF const &_f); CVoid mvo(D FF const &_f); unsigned long mul(D FF const &_f); CPriv mpr(D FF const &_f); FF mff(D FF const &_f); auto maut(D FF const &_f) { return CP{_f, 1}; }
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:169: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:258: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
inline TCOwn<CBase> g_Own; inline CBase *g_pB; inline COpaque *g_pO; inline CHandle g_H; inline CPimpl g_I; inline CVoid g_Vo; inline unsigned long g_ul; inline CPriv g_Pr;
void b01() { L_; g_Own = mb(CLO); } // W a base's owner
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b02() { L_; auto r = mb(CLO); g_Own = NMib::fg_Move(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03() { L_; auto r = mb(CLO); r->f_Run(); } // C
void b04() { L_; g_pB = mr(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b05() { L_; g_pB = &mref(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b06() { L_; g_pO = mo(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07() { L_; g_pv = mvd(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b08() { L_; g_I = mi(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b09() { L_; auto r = mi(CLO); g_I = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b10() { L_; g_Vo = mvo(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b11() { L_; auto r = mvo(CLO); g_pv = r.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b12() { L_; g_Pr = mpr(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b13() { L_; auto r = mpr(CLO); g_Pr = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b14() { L_; g_f = mff(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b15() { L_; auto r = mff(CLO); g_f = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b16() { L_; auto r = mff(CLO); r(); } // C
void b17() { L_; g_P = maut(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCOwn<CBase> b18() { L_; return mb(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
TCOwn<CBase> b19() { L_; auto r = mb(CLO); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CPimpl b20() { L_; auto r = mi(CLO); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void b21() { L_; auto r = mb(CLO); g_pB = r.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b22() { L_; auto r = mb(CLO); g_pB = r.operator -> (); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:43: warning: 'r' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b23() { L_; TCOwn<CBase> r; { int M = 0; r = mb([&] { ++M; }); } r->f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CThin { ~CThin(); CBase *m_p = nullptr; }; CThin mt(D FF const &_f); inline CThin g_Th;
void b24() { L_; g_Th = mt(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b25() { L_; auto r = mt(CLO); g_Th = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b26() { L_; auto r = mt(CLO); g_pB = r.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b27() { L_; g_pB = mt(CLO).m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b28() { L_; g_ul = mul(CLO); } // W (open) a number: by 4.3.2 none
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b29() { L_; g_H = mh(CLO); } // W (open) the same
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CBase *b30() { L_; return mt(CLO).m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b31() { CThin r; { L_; r = mt(CLO); } r.m_p->f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what refers to it is kept here in 'r', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b32() { CThin r; { L_; r.m_p = mt(CLO).m_p; } r.m_p->f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what refers to it is kept here in 'r', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b33() { L_; g_Own = TCOwn<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NKept {
// what is made of the result's content by a class that keeps it, then put out
struct CBase { virtual ~CBase(); virtual void f_Run() const; int m_n = 0; };
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T *m_p; };
template <typename T> struct TCOwnU { TCOwnU(); TCOwnU(TCOwnU &&); TCOwnU &operator = (TCOwnU &&); ~TCOwnU(); explicit TCOwnU(T *_p); T *m_p; };
template <typename T> struct TCOwnD { TCOwnD(); ~TCOwnD(); explicit TCOwnD(DMibKeepsArgument T *_p); T *m_p; };
struct CThin { ~CThin(); CBase *m_p = nullptr; }; CThin mt(D FF const &_f); CBase *mr(D FF const &_f); inline CThin g_Th; inline TCOwn<CBase> g_Own; inline TCOwnU<CBase> g_OwnU; inline TCOwnD<CBase> g_OwnD;
struct CK { CK(DMibKeepsArgument CP const &_p); ~CK(); CP const *m_p; }; struct CKc { CKc(DMibKeepsCopyOfArgument CP const &_p); CKc(DMibKeepsCopyOfArgument CKc const &); CKc &operator = (DMibKeepsCopyOfArgument CKc const &); ~CKc(); CP m_P; }; CKc fg_Kc(); inline CKc g_Kc = fg_Kc();
struct CKf { CKf(DMibKeepsCopyOfArgument FF const &_f); ~CKf(); FF m_f; }; CKf fg_Kf(); inline CKf g_Kf = fg_Kf(); struct CKu { CKu(CP const &_p); ~CKu(); CP m_P; }; CKu fg_Ku(); inline CKu g_Ku = fg_Ku();
struct CSink { void f_Keep(DMibKeepsArgument CBase *_p); void f_KeepF(DMibKeepsCopyOfArgument FF const &_f); void f_U(CBase *_p); void f_Uc(FF const &_f); }; inline CSink g_S; void fg_KeepB(DMibKeepsArgument CBase *_p); void fg_UB(CBase *_p); void fg_KeepF(DMibKeepsCopyOfArgument FF const &_f);
void k01() { L_; g_Own = TCOwn<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k02() { L_; TCOwn<CBase> o(mt(CLO).m_p); g_Own = NMib::fg_Move(o); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k03() { L_; g_OwnU = TCOwnU<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k04() { L_; g_OwnD = TCOwnD<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k05() { L_; TCOwn<CBase> o(mt(CLO).m_p); o->f_Run(); } // C
void k06() { TCOwn<CBase> o; { L_; o = TCOwn<CBase>(mt(CLO).m_p); } o->f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCOwn<CBase> k07() { L_; return TCOwn<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k08() { L_; throw TCOwnD<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k09() { L_; g_pv = new TCOwn<CBase>(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k10() { L_; static TCOwn<CBase> s(mt(CLO).m_p); (void)s; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k11() { L_; g_Kc = CKc(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k12() { L_; CKc k(cp(CLO)); g_Kc = k; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k13() { L_; g_Kf = CKf(cp(CLO).m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k14() { L_; g_Ku = CKu(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k15() { L_; g_pv = new CKc(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CKc k16() { L_; return cp(CLO); } // W implicit
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CKc k17() { L_; return CKc(cp(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k18() { L_; g_S.f_Keep(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k19() { L_; g_S.f_KeepF(cp(CLO).m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k20() { L_; fg_KeepB(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k21() { L_; g_S.f_U(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k22() { L_; fg_UB(mt(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k23() { L_; fg_KeepF(cp(CLO).m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k24() { L_; CSink s; s.f_Keep(mt(CLO).m_p); } // not yet: C a local that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k25() { CSink s; { L_; s.f_Keep(mt(CLO).m_p); } g_i = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what refers to it is kept here in 's', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k26() { L_; g_Own = TCOwn<CBase>(mr(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k27() { L_; auto r = mt(CLO); g_Own = TCOwn<CBase>(r.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k28() { L_; CThin r; r = mt(CLO); g_Own = TCOwn<CBase>(r.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k29() { L_; CK k(cp(CLO)); (void)k; } // known, right but reported, as without the declaration (keeps a temporary) keeps a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here {{.*}}
struct CMk { TCOwn<CBase> m_o; CKc m_k; CMk(); void f1() { L_; m_o = TCOwn<CBase>(mt(CLO).m_p); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CMl { TCOwn<CBase> m_o; CMl(int L) : m_o(mt(CLO).m_p) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CMm2 { CKf m_o; CMm2(int L) : m_o(cp(CLO).m_f) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CMn2 { CP m_o; CMn2(int L) : m_o(cp(CLO)) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
struct CMo2 { FF m_o; CMo2(int L) : m_o(cp(CLO).m_f) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k30() { L_; TCOwn<CBase> a[1] = {TCOwn<CBase>(mt(CLO).m_p)}; g_Own = NMib::fg_Move(a[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CAg { TCOwn<CBase> m_o; }; inline CAg g_Ag; void k31() { L_; g_Ag = CAg{TCOwn<CBase>(mt(CLO).m_p)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k32() { L_; g_Own = g_b ? TCOwn<CBase>(mt(CLO).m_p) : TCOwn<CBase>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// plain twins of a holder local
void m01() { L_; CP r; r.m_f = CLO; g_Kc = CKc(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void m02() { L_; CP r; r.m_f = CLO; g_Kf = CKf(r.m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NMore {
// closer: which types say "can't hold", and twins of k by a plain holder
struct CBase { virtual ~CBase(); virtual void f_Run() const; int m_n = 0; }; struct CPlain { int m_n = 0; }; struct COpaque;
template <typename T> struct TCOwn { TCOwn(); TCOwn(TCOwn &&); TCOwn &operator = (TCOwn &&); ~TCOwn(); explicit TCOwn(DMibKeepsArgument T *_p); T *operator -> () const; T *f_Detach(); T *m_p; };
struct CR { TCOwn<CBase> m_p; int m_n; }; CR mk(D FF const &_f); TCOwn<CBase> mb(D FF const &_f); inline TCOwn<CBase> g_Own; inline CR g_R; struct COp { COpaque *m_p; ~COp(); }; COp mo(D FF const &_f); void fg_O(COpaque *); void fg_B(CBase *_p); void fg_Pl(CPlain *_p); void fg_V(void *_p); void fg_Bc(CBase const &_p); void fg_Own(TCOwn<CBase> _p); struct CPl { CPlain *m_p; ~CPl(); }; CPl mpl(D FF const &_f);
void q01() { L_; g_Own = TCOwn<CBase>(mb(CLO).f_Detach()); } // W detach and own again
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q02() { L_; auto r = mb(CLO); g_Own = TCOwn<CBase>(r.f_Detach()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q03() { L_; g_Own = NMib::fg_Move(mk(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q04() { L_; auto r = mk(CLO); g_Own = NMib::fg_Move(r.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q05() { L_; fg_Own(NMib::fg_Move(mk(CLO).m_p)); } // W by value, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q06() { L_; auto r = mk(CLO); fg_Own(NMib::fg_Move(r.m_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q07() { L_; fg_O(mo(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q08() { L_; fg_B(mb(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q09() { L_; fg_V(mb(CLO).m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q10() { L_; fg_Pl(mpl(CLO).m_p); } // W (open) a struct of a number
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q11() { L_; fg_Bc(*mb(CLO).m_p); } // W (open) lent to const
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q12() { L_; fg_Own(mb(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q13() { L_; g_R = mk(CLO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q14() { L_; auto r = mk(CLO); g_R.m_p = NMib::fg_Move(r.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCOwn<CBase> q15() { L_; auto r = mk(CLO); return NMib::fg_Move(r.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CDv : CBase { FF m_f; CDv(DMibKeepsCopyOfArgument FF const &_f); };
void q16() { L_; CDv d(CLO); fg_B(&d); } // W (open) the plain twin, by address of a local
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q17() { L_; TCOwn<CBase> r(new CDv(CLO)); g_Own = NMib::fg_Move(r); } // W the plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q18() { L_; fg_B(new CDv(CLO)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q19() { L_; [&](TCOwn<CBase> _o) { g_Own = NMib::fg_Move(_o); }(NMib::fg_Move(mk(CLO).m_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void q20() { L_; auto r = mk(CLO); NMib::NContainer::TCVector<TCOwn<CBase>> v; static NMib::NContainer::TCVector<TCOwn<CBase>> s; s.f_Insert(NMib::fg_Move(r.m_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NForm {
using NMib::NStr::CStr;
struct CBox { FF m_f; int m_n; }; CBox cb(HC FF const &_f); extern CBox g_Box; bool fg_C();
struct CBase { virtual ~CBase(); virtual void f_Run() const; int m_n = 0; }; struct CNoV { int m_n = 0; }; struct CFin final { int m_n = 0; }; enum EK { a_A };
struct CRes { CBase *m_p; CNoV *m_pN; CFin *m_pF; int *m_pi; EK m_e; CStr m_s; CStr *m_ps; void (*m_pfn)(); CBase m_b; CFin m_fin; ~CRes(); }; CRes mr(HC FF const &_f);
void fg_B(CBase *); void fg_Bc(CBase const &); void fg_N(CNoV *); void fg_F(CFin *); void fg_I(int *); void fg_E(EK); void fg_S(CStr const &); void fg_Ps(CStr *); void fg_Fn(void (*)()); void fg_FinC(CFin const &);
void x01() { CBox q; { int L = 0; q = cb([&] { ++L; }); } q.m_f(); } // W a local around it, the function object declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x02() { int L = 0; CBox q; q = cb([&] { ++L; }); q.m_f(); } // C
void x03() { CBox q; [&](int _n) { q = cb([&] { ++_n; }); }(1); q.m_f(); } // W a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a sco{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
void x04() { [&](int _n) { CBox q; q = cb([&] { ++_n; }); q.m_f(); }(1); } // C a local of the same call
void x05(int _n) { CBox q; q = cb([&] { ++_n; }); q.m_f(); } // C the function's own parameter
void x06() { CBox q; { int L = 0; auto l = [&] { ++L; }; q = cb(l); } q.m_f(); } // W a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void x07() { CBox q; { int L = 0; FF f = [&] { ++L; }; q = cb(f); } q.m_f(); } // W a named object
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
void x08() { int L = 0; CBox q; { FF f = [&] { ++L; }; q = cb(f); } q.m_f(); } // C only f ends, and it was copied
void x09() { int L = 0; CBox q; { auto l = [&] { ++L; }; q = cb(l); } q.m_f(); } // C
void x10() { int L = 0; fg_B(mr([&] { ++L; }).m_p); } // W a base
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x11() { int L = 0; fg_Bc(mr([&] { ++L; }).m_b); } // W an interface by reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x12() { int L = 0; fg_N(mr([&] { ++L; }).m_pN); } // W what derives from it isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x13() { int L = 0; fg_F(mr([&] { ++L; }).m_pF); } // C final, a number
void x14() { int L = 0; fg_I(mr([&] { ++L; }).m_pi); fg_E(mr([&] { ++L; }).m_e); } // C numbers
void x15() { int L = 0; fg_S(mr([&] { ++L; }).m_s); fg_Ps(mr([&] { ++L; }).m_ps); } // not yet: C strings
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x16() { int L = 0; fg_Fn(mr([&] { ++L; }).m_pfn); } // C a function
void x17() { int L = 0; fg_FinC(mr([&] { ++L; }).m_fin); } // C
void x18() { int L = 0; int n = mr([&] { ++L; }).m_p->m_n; (void)n; } // C a number read through it
void x19() { int L = 0; mr([&] { ++L; }).m_p->f_Run(); } // C run
void x20() { CBox q; for (int i = 0; i < 2; ++i) q = cb([&] { ++i; }); q.m_f(); } // W a loop's variable
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'i' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void x21() { int L = 0; { int &r = L; CBox q; q = cb([&] { ++r; }); q.m_f(); } } // C by a reference
}
