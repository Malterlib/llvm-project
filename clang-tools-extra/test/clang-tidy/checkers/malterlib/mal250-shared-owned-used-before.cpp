// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// Put into the object a shared owner owns after another use of it, or more than once (R215 (a)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibRunsGivenFunctionToCompletion
#define DMibRunsGivenFunctionToCompletion [[clang::annotate("malterlib-runs-given-function-to-completion")]]
#endif
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#ifndef DMibKeepsGivenFunction
#define DMibKeepsGivenFunction [[clang::annotate("malterlib-keeps-given-function")]]
#endif
#ifndef DMibKeepsArgument
#define DMibKeepsArgument [[clang::annotate("malterlib-keeps-argument")]]
#endif
#include "mal250-in-place-std.h"
using namespace NMib::NConcurrency;
#define DE DMibActorEntries(Destroy)
struct CEntry { int m_V = 0; }; using CMap = TCMap<int, CEntry>;
struct CD { int m_V = 0; CD(); CD(CD const &); ~CD(); }; struct CH { int const *m_p; }; struct CPair { int const *m_a; int m_b; };
struct CHr { int const &m_r; }; struct CHs { int const *m_p; CHs(); CHs &operator = (CHr const &_h); };
inline int const *g_p; inline int const *const *g_pp; inline void const *g_pv; inline CD const *g_pc; inline CH g_h; inline int g_n; inline int g_i; inline int g_ai[2]; inline CD g_D; inline CMap g_M; extern bool g_b; void fg_Dots(int, ...);
inline TCFunction<void ()> g_f;
// what a runner lends for one call by a pointer: it has ended when the run has
inline int const *fg_Lend(int const &_r) { return &_r; }
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
#define RUNNERS(k, ...) \
	template <typename F> decltype(auto) fg_In##k(DMibRunsGivenFunctionInPlace F &&_f) { return _f(__VA_ARGS__); } \
	template <typename F> decltype(auto) fg_InV##k(DMibRunsGivenFunctionInPlace F _f) { return _f(__VA_ARGS__); } \
	template <typename F> decltype(auto) fg_InM##k(DMibRunsGivenFunctionInPlace F &&_f) { while (g_b) _f(__VA_ARGS__); return _f(__VA_ARGS__); } \
	template <typename F> decltype(auto) fg_Done##k(DMibRunsGivenFunctionToCompletion F &&_f) { return _f(__VA_ARGS__); } \
	template <typename F> CFut fg_Before##k(DMibRunsGivenFunctionBeforeCompletion F &&_f) { _f(__VA_ARGS__); return {}; } \
	struct CRunner##k { template <typename F> decltype(auto) operator % (DMibRunsGivenFunctionInPlace F &&_f) const { return _f(__VA_ARGS__); } }; \
	struct CRunC##k { template <typename F> CRunC##k(DMibRunsGivenFunctionInPlace F &&_f) { _f(__VA_ARGS__); } };
struct CFut { CFut(); CFut(CFut &&) noexcept; bool await_ready() noexcept; void await_suspend(std::coroutine_handle<>) noexcept; void await_resume() noexcept; void *m_p = nullptr; };
CFut fg_Either(DMibReturnsPart() CFut &&_a, DMibReturnsPart() CFut &&_b); CFut fg_Other();
RUNNERS(0) RUNNERS(1, 1) RUNNERS(P, fg_Lend(1)) RUNNERS(D, g_D) RUNNERS(M, g_M)
#define MEMBER(k, ...) template <typename F> decltype(auto) f_In##k(DMibRunsGivenFunctionInPlace F &&_f) const { return _f(__VA_ARGS__); }
struct CRunner { MEMBER(0) MEMBER(1, 1) MEMBER(P, fg_Lend(1)) MEMBER(D, g_D) MEMBER(M, g_M) };
inline constexpr int gc_I = 1;

#include "malterlib-not-given-back.h"
template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T &operator * () const; T *operator -> () const; T *f_Get() const; };
#define PH DMibActorPhase(Destroy) void
using FF = TCFunction<void ()>;
struct CV { int const *m_p = nullptr; int m_n = 0; };
struct CDv { CD m_D; CD m_a[2]; int m_i = 0; CD const *m_pD = nullptr; };
// a keeper: declared to keep, written destructor or none
struct CK0 { void f_Keep(DMibKeepsArgument FF _f); void f_KeepV(DMibKeepsArgument CD const &_d); FF m_f; CD const *m_p = nullptr; };
struct CK1 { ~CK1(); CK1(); CK1(CK1 const &); void f_Keep(DMibKeepsArgument FF _f); void f_KeepV(DMibKeepsArgument CD const &_d); FF f_Take(); FF const &f_Get() const; void f_Run() const; FF m_f; CD const *m_p = nullptr; };
struct CReg { int m_i; void *m_p; };
struct CFilter { CD const *m_p; bool operator () () const; };
CReg fg_Register(DMibKeepsArgument CD const &_d);
CReg fg_RegisterF(DMibKeepsArgument FF _f);
CFilter fg_Filter(DMibKeepsArgument CD const &_d);
CD const &fg_Same(DMibReturnsPart() CD const &_d); int const *fg_Part(DMibReturnsPart() CD const &_d); int const &fg_PartR(DMibReturnsPart() CD const &_d);
CD const *fg_Und(CD const &_d); CD fg_MkD(); CDv fg_MkDv();
void fg_KeepS(DMibKeepsArgument CD const &_d); void fg_KeepF(DMibKeepsArgument FF _f); void fg_Look(CD const &_d); void fg_LookP(int const *_p); void fg_May();
template <typename F> void fg_RunF(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }

#ifndef DMibKeepsCopyOfArgument
#define DMibKeepsCopyOfArgument [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#endif
namespace NMib { template <typename T> void fg_Swap3(T &, T &); }
struct CSt { CD const *m_p = nullptr; FF m_f; ~CSt(); }; using PS = NMib::NStorage::TCSharedPointer<CSt>; inline PS g_S; template <typename T> struct TCV { void f_Ins(DMibKeepsCopyOfArgument T const &_v); void f_InsK(DMibKeepsArgument T const &_v); void f_InsU(T const &_v); T &operator [] (int); ~TCV(); }; inline TCV<PS> g_V; void fg_Und(PS const &); struct CHk { void f_Set(PS const &_p) { g_S = _p; } };
#define P CD L; PS p(new CSt); p->m_p = &L;
void fg_RefPS(PS &); void fg_RefPSP(PS *); void fg_Dots(int, ...); void fg_RawKeep(DMibKeepsArgument CSt &); void fg_KeepPS(DMibKeepsArgument PS const &); struct CGd { CGd(PS const &); ~CGd(); }; inline FF *g_pF; inline CSt *g_pSt;
#include "malterlib-not-given-back.h"
struct CSw { int m_m9 = 0; CD const *m_p = nullptr; FF m_f; ~CSw(); void f_N() const; void f_Ch(); int f_Get() const; void f_Reg(DMibKeepsArgument FF _f); void f_RegV(DMibKeepsArgument CD const *_p); void f_RegC(DMibKeepsArgument FF _f) const; void f_RegOther(DMibKeepsArgument FF _f, CSt &_o); static void s_F(); static void s_G(CSw const &); void operator () (); bool operator == (CSw const &) const; operator int () const; CSw &operator = (CSw const &); CSw(); CSw(CSw const &); CSw(DMibKeepsArgument CD const *_p, int); CD const *f_P() const; DMibReturnsPart() CSw &f_Me(); void f_NG() const; virtual void f_V(); void f_Exp(this CSw const &); template <typename T> void f_T(T const &) const; }; struct CSd : CSw { void f_D(); void f_N2() const; }; struct CSb2 { void f_B(); int m_k; }; struct CSw3 : CSb2, CSw { }; using PW = NMib::NStorage::TCSharedPointer<CSw>; using PD = NMib::NStorage::TCSharedPointer<CSd>; using P3 = NMib::NStorage::TCSharedPointer<CSw3>; using PC = NMib::NStorage::TCSharedPointer<CSw const>; inline CSt g_St; bool operator < (CSw const &, CSw const &); template <typename T> struct TUqX { T *m_p; TUqX(T *); ~TUqX(); T *operator -> () const; };
#define PP CD L; PW p(new CSw); p->m_p = &L;
void fg_LookO2(CSw const &);void e01() { CD L; PW p(new CSw); for (int i = 0; i < 2; ++i) p->f_RegV(&L); } // C|W a registering call in a loop
// CHECK-MESSAGES-ON: :[[@LINE-1]]:101: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e02() { CD L; PW p(new CSw); for (int i = 0; i < 2; ++i) p->f_Reg([] { }); } // C|C nothing of it in
void e03() { CD L; PW p(new CSw); p->m_p = &L; for (int i = 0; i < 2; ++i) p->f_Reg([] { }); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e04() { CD L; PW p(new CSw(&L, 1)); p->f_Reg([] { }); } // C|W made with it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e05() { CD L; PW p(new CSw); auto l = [&] { p->m_p = &L; }; l(); p->f_Reg([] { }); } // C|W by a closure before
// CHECK-MESSAGES-ON: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e06() { CD L; PW p(new CSw); auto &r = *p; r.m_p = &L; p->f_Reg([] { }); } // C|W by a name before
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e07() { CD L; PW p(new CSw); PW q = p; q->m_p = &L; p->f_Reg([] { }); } // C|W by another share
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e08() { CD L; PW p(new CSw); p->f_Reg([] { }); p->m_p = &L; } // C|W put in after (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e09() { CD L; PW p(new CSw); if (g_b) p->m_p = &L; p->f_Reg([] { }); } // C|W on a way
// CHECK-MESSAGES-ON: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e10() { CD L; PW p(new CSw); if (g_b) { p->m_p = &L; return; } p->f_Reg([] { }); } // C|W the other way (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e11() { CD L; PW p(new CSw); [&] { p->f_RegV(&L); }(); } // C|W known (right: C|C) in a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e12() { CD L; PW p(new CSw); auto l = [&] { p->f_RegV(&L); }; l(); l(); } // C|W a closure run twice
// CHECK-MESSAGES-ON: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e13() { CD L; PW p(new CSw); p->f_RegV(&L); p->f_RegV(nullptr); } // C|W twice
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e14() { CD L; PW p(new CSw); (void)p.f_Get(); p->f_RegV(&L); } // C|W known (right: C|C) only read before
// CHECK-MESSAGES-ON: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e15() { CD L; PW p(new CSw); p->m_m9 = 1; p->f_RegV(&L); } // C|W known (right: C|C) a number set before
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void e16() { CD L; PW p(new CSd); static_cast<CSd &>(*p).f_RegV(&L); } // C|W by a cast (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
