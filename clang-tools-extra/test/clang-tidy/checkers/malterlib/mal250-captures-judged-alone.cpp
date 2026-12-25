// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// Each capture of a closure that a later local keeps is judged by itself: one that isn't told, a list that is moved in, doesn't make
// the others leave, and a wrong one is reported beside a right one. W is a defect, C is right;
// "known" marks a line whose report differs from that.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
#ifndef DMibRunsToCompletion
#define DMibRunsToCompletion [[clang::annotate("malterlib-runs-to-completion")]]
#endif
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#define KA DMibKeepsArgument
#define KC DMibKeepsCopyOfArgument
#define RP DMibReturnsPart()
struct CS { CS(); CS(CS const &); CS &operator = (CS const &); ~CS(); void f_Set(int _n); int f_Get() const; int m_n; RP CS &f_Me(); };
// a function object as the framework's: undeclared (FU) and declared (FK)
template <typename T> struct TFU; template <typename R, typename ...P> struct TFU<R (P...)> { TFU(); ~TFU(); TFU(TFU const &) = default; TFU(TFU &&) = default; TFU &operator = (TFU const &) = default; TFU &operator = (TFU &&) = default; template <typename F> requires (!__is_same(__remove_cvref(F), TFU)) TFU(F &&_f) { mp_p = new auto(_f); } template <typename F> requires (!__is_same(__remove_cvref(F), TFU)) TFU &operator = (F &&_f) { mp_p = new auto(_f); return *this; } R operator () (P...) const; void *mp_p = nullptr; };
template <typename T> struct TFK; template <typename R, typename ...P> struct TFK<R (P...)> { TFK(); ~TFK(); TFK(KC TFK const &); TFK(KC TFK &&); TFK &operator = (KC TFK const &); TFK &operator = (KC TFK &&); template <typename F> requires (!__is_same(__remove_cvref(F), TFK)) TFK(KA F &&_f) { mp_p = new auto(_f); } template <typename F> requires (!__is_same(__remove_cvref(F), TFK)) TFK &operator = (KA F &&_f) { mp_p = new auto(_f); return *this; } R operator () (P...) const; void *mp_p = nullptr; };
template <typename T> struct TVU { TVU(); ~TVU(); T &f_Insert(); T &f_Insert(T const &_v); T &f_Insert(T &&_v); T &operator [] (int _i); T *begin(); T *end(); void f_Clear(); T *m_p; };
template <typename T> struct TVK { TVK(); ~TVK(); RP T &f_Insert(); RP T &f_Insert(KC T const &_v); RP T &f_Insert(KC T &&_v); RP T &operator [] (int _i); RP T *begin(); RP T *end(); void f_Clear(); T *m_p; };
template <typename T> struct TVP { TVP(); ~TVP(); RP T &f_Insert(); RP T &f_Insert(T const &_v); RP T &f_Insert(KA T &&_v); RP T &operator [] (int _i); RP T *begin(); RP T *end(); void f_Clear(); T *m_p; };
template <typename T> using TFP = NMib::NFunction::TCFunction<T>; template <typename T> using TFQ = TFU<T>; template <typename T> using TVQ = TVP<T>;
template <typename T> struct TMK { TMK(); ~TMK(); RP T &operator [] (int _i); T *m_p; };
struct CRule { int m_n; }; struct CBuild { int m_n = 0; CRule *m_pRule = nullptr; };
void fg_Run(DMibRunsGivenFunctionInPlace TFU<void ()> const &_f); template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } bool fg_C();
struct CCat { template <typename F> void operator / (F &&_f) const; }; CCat fg_Cat(int); template <typename F> void fg_Und(F &&_f); template <typename F> void fg_Und(F &&_f) { _f(); } template <typename F> void CCat::operator / (F &&_f) const { _f(); } void fg_UndF(TFU<void ()> const &_f);
template <typename T> struct TAc { TAc(int); TAc(TAc const &); ~TAc(); T *operator -> () const; T *m_p; }; template <typename T> struct TAR { TAR(int); TAR(TAR const &); ~TAR(); RP T *operator -> () const; T *m_p; }; void fg_Chk(TAc<int> const &_p); struct CGl { template <typename F> void operator / (F &&_f) const; }; template <typename F> void CGl::operator / (F &&_f) const { static auto s = _f; s(); }
struct CDB { template <typename F> DMibNotCoroutine TCFuture<int> operator / (DMibRunsGivenFunctionBeforeCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDB::operator / (F &&_f) const { _f(); return {
}; }
struct CDC { template <typename F> DMibNotCoroutine TCFuture<int> operator / (DMibRunsToCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDC::operator / (F &&_f) const { _f(); return {
}; }
struct CDI { template <typename F> DMibNotCoroutine TCFuture<int> operator / (DMibRunsGivenFunctionInPlace F &&_f) const; }; template <typename F> TCFuture<int> CDI::operator / (F &&_f) const { _f(); return {
}; }
struct CDN { template <typename F> TCFuture<int> operator / ( F &&_f) const; }; template <typename F> TCFuture<int> CDN::operator / (F &&_f) const { _f(); return {
}; }
template <typename T> struct TMF { T *f_Find(int _n); RP T *f_FindR(int _n); T *m_p; }; struct COpts { bool f_On(int _n) const; int m_n; }; struct CInt { TMF<COpts *> m_By; };
template <typename C, typename F> TCFuture<int> fg_ParU(C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibRunsToCompletion TCFuture<int> fg_ParC(C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> TCFuture<int> fg_ParP(DMibRunsGivenFunctionBeforeCompletion C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> TCFuture<int> fg_ParN(DMibNotGivenBack C &&_c, DMibRunsGivenFunctionBeforeCompletion F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibNotCoroutine TCFuture<int> fg_ParI(DMibRunsGivenFunctionInPlace C &&_c, DMibRunsGivenFunctionInPlace F &&_f, bool _b) { return {
}; }
template <typename C, typename F> DMibNotCoroutine DMibRunsToCompletion TCFuture<int> fg_PA(DMibNotGivenBack C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibNotCoroutine DMibRunsToCompletion TCFuture<int> fg_PB(DMibRunsGivenFunctionInPlace C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibRunsToCompletion TCFuture<int> fg_PC(DMibRunsGivenFunctionBeforeCompletion C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibRunsToCompletion TCFuture<int> fg_PD(C &&_c, F &&_f, bool _b) { return {}; }
#define RR DMibReturnsReachable()
template <typename T> struct TLs { struct CIt { explicit operator bool () const; T &operator * () const; CIt &operator ++ (); T *m_p; }; CIt f_It(); T *m_p; }; template <typename T> struct TLr { struct CIt { explicit operator bool () const; RR T &operator * () const; CIt &operator ++ (); T *m_p; }; RP CIt f_It(); T *m_p; };
namespace NZ {
inline TFP<void ()> g_Fn8;
struct CB { CS *m_p; };
struct CX { CInt *mp_pI; void f_Me(int _n);
using FF = TFP<void ()>; template <typename T> using TV = TVP<T>;
	TCFuture<int> h01(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_PA(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // C container A
	TCFuture<int> h02(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_PB(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // C container B
	TCFuture<int> h03(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_PC(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W container C, not told what is done with it
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> h04(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_PD(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W container D, the same
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> h05(int _a) { TLs<CS> St; TV<FF> v; auto g = [&](CS const &_c) { f_Me(_c.f_Get()); }; TV<FF> w; for (auto i = St.f_It(); i; ++i) w.f_Insert([pS = &*i, &g]() mutable { g(*pS); }); co_await fg_PA(w, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W? an element by an iterator that declares nothing TLs
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> h06(int _a) { TLs<CS> St; TV<FF> w; TV<CS *> Cur; auto fA = [&](auto &&_F) { for (auto i = _F.f_It(); i; ++i) { Cur.f_Insert(&*i); w.f_Insert([this, F = NMib::fg_Move(Cur)]() mutable { for (auto p : F) p->f_Set(1); }); } }; fA(St); co_await fg_PA(w, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W? a moved list of such, TLs
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'i' ends with its scope, but what refers to it is kept here in 'Cur', which is declared in a scope enclosing 'i''s and can be read after 'i' ends; keep it only in what en{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:169: warning: 'i' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	TCFuture<int> h07(int _a) { TLr<CS> St; TV<FF> v; auto g = [&](CS const &_c) { f_Me(_c.f_Get()); }; TV<FF> w; for (auto i = St.f_It(); i; ++i) w.f_Insert([pS = &*i, &g]() mutable { g(*pS); }); co_await fg_PA(w, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W? an element by an iterator that declares nothing TLr
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'St' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:162: warning: 'i' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	TCFuture<int> h08(int _a) { TLr<CS> St; TV<FF> w; TV<CS *> Cur; auto fA = [&](auto &&_F) { for (auto i = _F.f_It(); i; ++i) { Cur.f_Insert(&*i); w.f_Insert([this, F = NMib::fg_Move(Cur)]() mutable { for (auto p : F) p->f_Set(1); }); } }; fA(St); co_await fg_PA(w, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W? a moved list of such, TLr
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'i' ends with its scope, but what refers to it is kept here in 'Cur', which is declared in a scope enclosing 'i''s and can be read after 'i' ends; keep it only in what en{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:169: warning: 'St' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:169: warning: 'i' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	TCFuture<int> h09(int _a) { TV<FF> v; { CS s; TV<CS *> Cur; Cur.f_Insert(&s); v.f_Insert([F = NMib::fg_Move(Cur)]() mutable { for (auto p : F) p->f_Set(1); }); } co_await fg_PA(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }, true); co_return 0; } // W the list refers to a local
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	void h10(int _a) { TV<FF> v; { CS s; TV<CS *> Cur; Cur.f_Insert(&s); v.f_Insert([this, F = NMib::fg_Move(Cur), &_a]() mutable { for (auto p : F) p->f_Set(_a); }); } for (auto &x : v) x(); } // W the same beside a right one
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	void h11(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, F = NMib::fg_Move(Cur), &s]() mutable { for (auto p : F) p->f_Set(s.f_Get()); }); for (auto &x : v) x(); } // C an unknown list beside a right one
	void h12(int _a) { TV<FF> v; { CS s; CS t; CS *p = _a ? &t : nullptr; v.f_Insert([p, &_a] { p->f_Set(_a); }); } for (auto &x : v) x(); } // W a pointer to a local beside a right one
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void h13(int _a) { TV<FF> v; { CS s; FF g = [&] { s.f_Set(1); }; v.f_Insert([g, &_a] { g(); (void)_a; }); } for (auto &x : v) x(); } // W a function object beside a right one
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void h14(int _a) { TV<FF> v; { CS s; FF g; g = [&] { s.f_Set(1); }; v.f_Insert([g, &_a] { g(); (void)_a; }); } for (auto &x : v) x(); } // W the same, set later
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void h15(int _a) { TV<FF> v; { CS s; auto g = [&] { s.f_Set(1); }; v.f_Insert([h = g, &_a] { h(); (void)_a; }); } for (auto &x : v) x(); } // W a closure beside a right one
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	void h16(int _a) { TV<FF> v; { CS s; CB b{&s}; v.f_Insert([b, &_a] { b.m_p->f_Set(_a); }); } for (auto &x : v) x(); } // W a struct beside a right one
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
	void h17(int _a) { CS s; TV<FF> v; auto fA = [&](auto &&_x) { v.f_Insert([&] { s.f_Set(1); }); }; fA(1); fA('a'); for (auto &x : v) x(); } // C in a generic closure
	void h18(int _a) { TV<FF> v; { CS s; auto fA = [&](auto &&_x) { v.f_Insert([&] { s.f_Set(1); }); }; fA(1); fA('a'); } for (auto &x : v) x(); } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void h19(int _a) { CS s; TV<FF> v; auto fA = [&](auto &&_x) { v.f_Insert([&] { s.f_Set(1); }); g_Fn8 = v[0]; }; fA(1); for (auto &x : v) x(); } // W and one leaves there
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void h20(int _a) { TV<FF> v; auto fA = [&](auto _x) { v.f_Insert([&] { _x = 1; }); }; fA(1); for (auto &x : v) x(); } // W its own parameter
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_x' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
};
}
