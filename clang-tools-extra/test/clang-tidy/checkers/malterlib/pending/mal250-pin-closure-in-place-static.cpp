// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// One notion of a closure in place for the value rules, here DMibStaticStorage: a local read by reference in it stays tracked
// (R32), one assigned in it has the new value (R40), a reference to a local is another name of it (R28), a parameter is what
// each call gives, the result what is returned to that call, an init capture what it is made from (R39), and a closure kept in
// an init capture of one in place is in place (R41). A closure that leaves proves nothing.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
inline constexpr CD gc_E;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_Look(CD const *_p);
template <typename tf_F> void fg_InPlace(DMibRunsGivenFunctionInPlace tf_F &&_f) { _f(); }
template <typename tf_F> void fg_Later(tf_F _f) { (void)_f; }
void f_2() { CD const *p = &gc_D; auto f = [&] { fg_Look(p); }; f(); fg_Need(p); } // C [2.1.5] named
void f_3() { CD const *p = &gc_D; fg_InPlace([&] { fg_Need(p); }); } // C [2.1.5] read in the body, given in place
void f_5() { CD Local; CD const *p = &Local; auto f = [&] { p = &gc_D; }; f(); fg_Need(p); } // C [2.1.5] assigned on every way before the use
void f_7() { auto f = [](CD const *_p) { fg_Need(_p); }; f(&gc_D); f(&gc_E); } // C [3.3.3] of two calls
void f_8() { auto f = [] { return &gc_D; }; fg_Need(f()); } // C [3.3.4] the result
void f_9() { auto f = [](CD const *_p) { return _p; }; fg_Need(f(&gc_D)); } // C [3.3.4] the result is the parameter
void f_11() { CD const *p = &gc_D; [&r = p] { fg_Need(r); }(); } // C [2.2.1] an init capture by reference is another name
void f_14() { auto f = [] { return &gc_D; }; [g = f] { fg_Need(g()); }(); } // C [3.2.4] a closure in an init capture of one in place
NMib::NConcurrency::TCFuture<int> f_15() { CD const *p = &gc_D; co_await [&]() -> NMib::NConcurrency::TCFuture<int> { fg_Need(p); co_return 1; }(); fg_Need(p); co_return 1; } // C [3.2.9] a coroutine closure awaited where it is called
struct CTarget : CActor { int f_Run(DMibStaticStorage CD const *_p); };
void f_16() { CD const *p = &gc_D; [&](this auto &&_fSelf) { fg_Need(p); }(); } // C [3.1.2] an explicit object parameter
void f_18(TCActor<CTarget> _Actor) { CD const *p = &gc_D; (void)_Actor(&CTarget::f_Run, fg_Move(p)).f_Call(); } // C [2.3.2] a recognised move into an actor call
