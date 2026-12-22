// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A shared owner given away gives a share (R197). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
void a01() { P g_V.f_Ins(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { P g_V.f_InsK(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:27: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a03() { P g_V.f_InsU(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { P TCV<PS> v; v.f_Ins(p); } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { P TCV<PS> v; v.f_Ins(p); g_S = v[0]; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { P TCV<PS> v; v.f_Ins(p); g_V = v; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { TCV<PS> v; P v.f_Ins(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { P TCV<PS> v; v.f_InsK(p); g_S = v[0]; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:46: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a09() { P CHk h; h.f_Set(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { P auto l = [](PS const &_q) { g_S = _q; }; l(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { P auto l = [&](TCV<PS> &_v) { _v.f_Ins(p); }; l(g_V); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CD L; PS p(new CSt); g_V.f_Ins(p); p->m_p = &L; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { P PS const &r = p; g_V.f_Ins(r); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { P fg_Und(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { P fg_RefPS(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b02() { P fg_RefPSP(&p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b03() { P g_pv = &p; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:23: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04() { P CGd g(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b05() { P static CGd g(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b06() { P new CGd(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b07() { P g_pSt = p.f_Get(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:24: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b08() { P g_pSt = &*p; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:24: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b09() { P fg_RawKeep(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:27: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void b10() { P auto q = new PS(p); g_pv = q; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b11() { P PS a[2] = {p, p}; g_S = a[1]; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b12() { P struct S { PS q; } s{p}; g_S = s.q; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b13() { P PS q; q = p; g_S = q; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b14() { P PS q; q = p; } // C|W known (right: C|C)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b15() { P g_f = [p] { (void)p; }; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b16() { P throw p; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b17() { P auto l = [&] { return p; }; g_S = l(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b18() { P auto l = [p] { return p; }; g_S = l(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b19() { P NMib::fg_Swap3(p, g_S); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b20() { P (g_b ? g_S : g_S) = p; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b21() { P NMib::NStorage::TCSharedPointer<CSt const> q = p; g_pv = &*q; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
