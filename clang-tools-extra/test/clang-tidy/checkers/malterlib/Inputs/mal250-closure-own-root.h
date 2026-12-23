#pragma once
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
inline int const *fg_Lend(DMibReturnsPart() int const &_r) { return &_r; }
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
