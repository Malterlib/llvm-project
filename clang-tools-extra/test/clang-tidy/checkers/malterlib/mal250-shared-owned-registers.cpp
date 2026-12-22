// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Put into the object a shared owner owns by a function declared to keep it (R215 (a)): no way out as long as nothing was put there before. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
struct CSp1 { FF m_f; FF m_g; CD const *m_p = nullptr; void f_Register(DMibKeepsArgument FF _f); void f_RegV(DMibKeepsArgument CD const *_p); void f_N() const; }; using PSp = NMib::NStorage::TCSharedPointer<CSp1>;
void r01() { CD L; PSp p(new CSp1); p->f_Register([&] { g_n = L.m_V; }); } // C|W known (right: C|C) one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r02() { CD L; PSp p(new CSp1); p->f_Register([&] { g_n = L.m_V; }); p->f_Register([&] { g_n = L.m_V + 1; }); } // C|W two of them
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:89: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r03() { CD L; PSp p(new CSp1); p->m_p = &L; p->f_Register([] { }); } // C|W it holds a view, given a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r04() { CD L; PSp p(new CSp1); p->m_p = &L; p->f_RegV(nullptr); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r05() { CD L; PSp p(new CSp1); p->f_RegV(&L); p->f_Register([] { }); } // C|W put in both
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void r06() { CD L; PSp p(new CSp1); p->f_Register([&] { g_n = L.m_V; }); p->f_N(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r07() { CD L; PSp p(new CSp1); p->m_f = [&] { g_n = L.m_V; }; p->f_Register([] { }); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r08() { CD L; PSp p(new CSp1); for (int i = 0; i < 2; ++i) p->f_Register([&] { g_n = L.m_V; }); } // C|W in a loop
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
