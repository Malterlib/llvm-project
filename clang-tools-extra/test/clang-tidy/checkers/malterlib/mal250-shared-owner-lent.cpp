// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A shared owner given to a parameter to const is a share, of a constructor too (R197, R202 (e)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-concurrency.h"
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

#ifndef DMibKeepsCopyOfArgument
#define DMibKeepsCopyOfArgument [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#endif
using FF = TCFunction<void ()>; struct CSt { CD const *m_p = nullptr; FF m_f; ~CSt(); }; using PS = NMib::NStorage::TCSharedPointer<CSt>; inline PS g_S; void fg_Und(PS const &); void fg_UndV(PS); PS fg_SameS(PS const &); struct CTake { CTake(PS const &); }; struct CTakeV { CTakeV(PS); }; struct CTakeK { CTakeK(DMibKeepsCopyOfArgument PS const &); }; struct CAgg { PS m_p; }; inline CTake *g_pT; inline CTake g_T(g_S); extern void (*g_pfs)(PS const &); extern void (*g_pfv)(PS); struct COb { void f_1(PS const &) const; void f_2(PS const &); void operator () (PS const &) const; static void fs_3(PS const &); }; inline COb g_Ob; void fg_B(PS const &_p) { g_S = _p; } void fg_N(PS const &_p) { (void)_p; } inline TCFunction<void (PS const &)> g_FnS; void fg_P(PS const *); template <typename T> void fg_T(T const &); template <typename T> void fg_Fw(T &&); int fg_Cnt(PS const &); void fg_KC(DMibKeepsCopyOfArgument PS const &);
#define P CD L; PS p(new CSt); p->m_p = &L;
void a01() { P fg_Und(p); } // C|W und
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { P fg_UndV(p); } // C|W by-value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { P fg_SameS(p); } // C|W result-dropped
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { P fg_P(&p); } // C|W pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { P CTake t(p); } // C|W ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { P new CTake(p); } // C|W ctor-new
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { P g_T = CTake(p); } // C|W ctor-stored
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { P static CTake t(p); } // C|W ctor-static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { P CTakeV t(p); } // C|W ctor-value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { P CTakeK t(p); } // C|W ctor-keeps-local (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { P static CTakeK t(p); } // C|W ctor-keeps-static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { P CAgg a{p}; } // C|W known (right: C|C) aggregate-local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { P static CAgg a{p}; } // C|W aggregate-static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { P g_pfs(p); } // C|W function-pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { P g_pfv(p); } // C|W function-pointer-value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { P g_Ob.f_1(p); } // C|W const-member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17() { P g_Ob.f_2(p); } // C|W member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a18() { P g_Ob(p); } // C|W call-operator
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { P COb::fs_3(p); } // C|W static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a20() { P fg_B(p); } // C|W body-keeps
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a21() { P g_FnS(p); } // C|W function-object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a22() { P fg_T(p); } // C|W template
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a23() { P fg_Fw(p); } // C|W forwarding
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a24() { P fg_KC(p); } // C|W declared-copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a25() { P fg_Cnt(p); } // C|W number
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a26() { P PS const &r = p; fg_Und(r); } // C|W by-reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a27() { P PS q = p; fg_Und(q); } // C|W by-copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a28() { P auto l = [&] { fg_Und(p); }; l(); } // C|W in-a-closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a29() { P auto l = [p] { fg_Und(p); }; l(); } // C|W copied-into-a-closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a30() { P PS q = p; } // C|W known (right: C|C) copy-local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a31() { P g_n = p->m_p->m_V; } // C|W read (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a32() { P if (p == g_S) g_n = 1; } // C|W compared (reported as on the pushed head until the only-owner proof lands: R234)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
