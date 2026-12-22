// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The object a shared owner owns, lent to a parameter that declares nothing (R200 (d)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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

struct CIn { CD const *m_p = nullptr; };
struct CSt { CD const *m_p = nullptr; FF m_f; CIn m_In; int m_n = 0; int f_N() const; CD const *f_Get() const; void f_Out(CSt &) const; void f_Mut(); ~CSt(); };
using PS = NMib::NStorage::TCSharedPointer<CSt>; using PU = TCUniquePointer<CSt>;
void fg_LookO(CSt const &); void fg_LookP(CSt const *); void fg_LookN(DMibNotGivenBack CSt const &); void fg_LookI(CIn const &); void fg_LookC(int const &); void fg_LookV(int); void fg_Ch(CSt &); inline void fg_LookB(CSt const &_s) { g_n = _s.m_n; } inline void fg_LookBK(CSt const &_s) { g_pc = _s.m_p; } CD const *fg_From(CSt const &); struct CRd { CRd(CSt const &); int m_n; }; struct CRdK { CRdK(CSt const &); CD const *m_p; };
template <typename T> void fg_LookT(T const &);
#define P CD L; PS p(new CSt); p->m_p = &L;
void a01() { P fg_LookO(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { P fg_LookP(&*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { P fg_LookP(p.f_Get()); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { P CSt &r = *p; fg_LookO(r); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { P CSt const &r = *p; fg_LookO(r); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { P CSt *q = p.f_Get(); fg_LookO(*q); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { P auto l = [&] { fg_LookO(*p); }; l(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { P auto l = [](CSt const &_s) { fg_LookO(_s); }; l(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { P if (g_b) fg_LookO(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { P PS q = p; fg_LookO(*q); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CD L; PS p(new CSt); fg_LookO(*p); p->m_p = &L; } // C|W before: no order is asked
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { P CRdK r(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { P fg_LookT(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { P (void)fg_From(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { P fg_LookI(p->m_In); } // C|W another part: not told apart
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { CD L; PS p(new CSt); p->m_In.m_p = &L; fg_LookI(p->m_In); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17() { P (void)p->f_N(); } // C|W temporary (R215 (a), R218, Q164): called on, const
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a18() { P (void)(*p).f_Get(); } // C|W temporary (R215 (a), R218, Q164): called on, const
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { P fg_LookO(static_cast<CSt const &>(*p)); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a20() { P fg_LookO(g_b ? *p : *p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c01() { P fg_LookN(*p); } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c02() { P fg_LookC(p->m_n); } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c03() { P fg_LookV(p->m_n); } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c04() { P fg_LookB(*p); } // C|W a body that keeps nothing
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c05() { P } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c06() { P auto &r = *p; g_n = r.m_n; } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c07() { P if (p->m_p == &L) g_n = 1; } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c08() { P p->m_p = nullptr; } // C (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w01() { P fg_LookBK(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w02() { P fg_Ch(*p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u01() { CD L; PU p(new CSt); p->m_p = &L; fg_LookO(*p); } // C unique: silent on both heads
void u02() { CD L; CSt s; s.m_p = &L; fg_LookO(s); } // C plain: silent on both heads
