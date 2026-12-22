// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A closure that a closure in place returns is held by what holds the result of each call (7.5.2, 3.3.4). W is a defect, C is right;
// "known" marks a line whose report differs from that.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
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
inline TFP<void ()> g_Fn;
namespace NP { using FF = TFP<void ()>; struct CSpec; struct CSec { void f_Reg(int _n, KC FF &&_f); void *m_p; void *m_q; }; struct CSpec { CSpec(); ~CSpec(); RP CSec f_AddSec(int); void f_Reg(int _n, KC FF &&_f); }; using PS = NMib::NStorage::TCSharedPointer<CSpec>; struct CCl { CCl( PS const &_p); ~CCl(); int f_Run(); PS m_p; }; inline CSec g_Sec; inline PS g_pS; PS fs_Mk();
void e01() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } } // known, right: C RunParams
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e02() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { PS pS = fs_Mk(); { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); } CCl c(pS); c.f_Run(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e03() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // known, right: C direct
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e04() { PS pS = fs_Mk(); { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e05() { CS s; PS pS = fs_Mk(); pS->f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // known, right: C into the owned object
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e06() { PS pS = fs_Mk(); { CS s; pS->f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e07() { CS s; CSpec S; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C a local object, at once
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e08() { CSpec S; { CS s; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e09() { CS s; CSpec S; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e10() { CSpec S; { CS s; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e11() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; FF f = fC(&s); f(); } // C a function object of what it gives
void e12() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; FF f; { CS s; f = fC(&s); } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e13() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; auto f = fC(&s); f(); } // C the closure itself
void e14() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; TVP<FF> v; v.f_Insert(fC(&s)); } // C a list
void e15() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; TVP<FF> v; { CS s; v.f_Insert(fC(&s)); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
FF e16() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; return fC(&s); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e17() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s, t; FF f = fC(&s); g_Fn = fC(&t); f(); } // W the second call leaves
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e18() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_Sec = Sec; } // W the handle leaves
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'pS' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void e19() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_pS = pS; } // W the owner leaves
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e20() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); g_pS = pS; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NS { using FF = TFP<void ()>; struct CSpec; struct CSec { void f_Reg(int _n, KC FF &&_f); void *m_p; void *m_q; }; struct CSpec { CSpec(); ~CSpec(); RP CSec f_AddSec(int); void f_Reg(int _n, KC FF &&_f); }; using PS = NMib::NStorage::TCSharedPointer<CSpec>; struct CCl { CCl(KC PS const &_p); ~CCl(); int f_Run(); PS m_p; }; inline CSec g_Sec; inline PS g_pS; PS fs_Mk();
void e01() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = new CSpec; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } } // known, right: C RunParams
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e02() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { PS pS = new CSpec; { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); } CCl c(pS); c.f_Run(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e03() { CS s; PS pS = new CSpec; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // known, right: C direct
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e04() { PS pS = new CSpec; { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e05() { CS s; PS pS = new CSpec; pS->f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // C into the owned object (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e06() { PS pS = new CSpec; { CS s; pS->f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e07() { CS s; CSpec S; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C a local object, at once
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e08() { CSpec S; { CS s; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e09() { CS s; CSpec S; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e10() { CSpec S; { CS s; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e11() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; FF f = fC(&s); f(); } // C a function object of what it gives
void e12() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; FF f; { CS s; f = fC(&s); } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e13() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; auto f = fC(&s); f(); } // C the closure itself
void e14() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; TVP<FF> v; v.f_Insert(fC(&s)); } // C a list
void e15() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; TVP<FF> v; { CS s; v.f_Insert(fC(&s)); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
FF e16() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; return fC(&s); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e17() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s, t; FF f = fC(&s); g_Fn = fC(&t); f(); } // W the second call leaves
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e18() { CS s; PS pS = new CSpec; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_Sec = Sec; } // W the handle leaves
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:110: warning: 'pS' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void e19() { CS s; PS pS = new CSpec; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_pS = pS; } // W the owner leaves
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e20() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = new CSpec; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); g_pS = pS; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NJ { using FF = TFP<void ()>; struct CSpec; struct CSec { void f_Reg(int _n, KA FF &&_f); void *m_p; void *m_q; }; struct CSpec { CSpec(); ~CSpec(); RP CSec f_AddSec(int); void f_Reg(int _n, KA FF &&_f); }; using PS = NMib::NStorage::TCSharedPointer<CSpec>; struct CCl { CCl(RP PS const &_p); ~CCl(); int f_Run(); PS m_p; }; inline CSec g_Sec; inline PS g_pS; PS fs_Mk();
// CHECK-MESSAGES: :[[@LINE-1]]:299: warning: '_p' is declared to be what 'CCl' returns a part of (DMibReturnsPart), but 'CCl' returns 'void'{{.*}}
void e01() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } } // known, right: C RunParams
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e02() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { PS pS = fs_Mk(); { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); } CCl c(pS); c.f_Run(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e03() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // known, right: C direct
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e04() { PS pS = fs_Mk(); { CS s; auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e05() { CS s; PS pS = fs_Mk(); pS->f_Reg(1, [&] { s.f_Set(1); }); CCl c(pS); c.f_Run(); } // known, right: C into the owned object
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e06() { PS pS = fs_Mk(); { CS s; pS->f_Reg(1, [&] { s.f_Set(1); }); } CCl c(pS); c.f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e07() { CS s; CSpec S; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C a local object, at once
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e08() { CSpec S; { CS s; S.f_AddSec(1).f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e09() { CS s; CSpec S; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } // known, right: C
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e10() { CSpec S; { CS s; auto Sec = S.f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e11() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; FF f = fC(&s); f(); } // C a function object of what it gives
void e12() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; FF f; { CS s; f = fC(&s); } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e13() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; auto f = fC(&s); f(); } // C the closure itself
void e14() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; TVP<FF> v; v.f_Insert(fC(&s)); } // C a list
void e15() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; TVP<FF> v; { CS s; v.f_Insert(fC(&s)); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
FF e16() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s; return fC(&s); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e17() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; CS s, t; FF f = fC(&s); g_Fn = fC(&t); f(); } // W the second call leaves
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e18() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_Sec = Sec; } // W the handle leaves
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'pS' ends with its scope, but what is kept here refers to it (given to a parameter declared DMi{{.*}}
void e19() { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, [&] { s.f_Set(1); }); g_pS = pS; } // W the owner leaves
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e20() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; PS pS = fs_Mk(); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); g_pS = pS; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
