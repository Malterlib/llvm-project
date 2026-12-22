// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What a closure gives a local on the ways an exception takes: handlers, rethrows, guards, coroutines. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
void b01() { int *l = nullptr; auto c = [&] { try { try { l = &t_V; fg_May(); } catch (int) { } } catch (...) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C an outer one in it catches everything
void b02() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); } catch (int) { } catch (...) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C two handlers
void b03() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); } catch (...) { fg_May(); } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W the handler throws
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b04() { int *l = nullptr; auto c = [&] { try { fg_May(); } catch (...) { l = &t_V; throw; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W stored in a handler, thrown on
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b05(int *l) try { auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; c(); } catch (...) { g_p = l; } // W a function-try-block
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b06(int *l) try { l = &t_V; fg_May(); l = nullptr; } catch (...) { g_p = l; } // W its direct twin
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b07() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { try { c(); } catch (...) { throw; } } catch (...) { g_p = l; } } // W rethrown to an outer
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b08() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; for (int i = 0; i < 2; ++i) { try { c(); } catch (...) { continue; } } g_p = l; } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b09() { int *l = nullptr; auto c = [&](auto _x) { l = &t_V; fg_May(); l = nullptr; }; try { c(1); } catch (...) { } g_p = l; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b10() { int *l = nullptr; auto c = [&](auto _x) { l = &t_V; fg_May(); l = nullptr; }; try { c(1); c('a'); } catch (...) { } g_p = l; } // W generic, twice
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b11() { int *l = nullptr; try { [&] { l = &t_V; fg_May(); l = nullptr; }(); } catch (...) { } g_p = l; } // W in place
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b12() { int *l = nullptr; try { [&] { l = &t_V; fg_May(); l = nullptr; }(); } catch (...) { return; } g_p = l; } // C the handler leaves
void b13() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; TCFunction<void ()> f = c; try { f(); } catch (...) { } g_p = l; } // W by a function object
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b14() { int *l = nullptr; auto c = [&l] { int **pp = &l; *pp = &t_V; fg_May(); *pp = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b15() { struct S { int *m_p; int *m_q; } s{}; auto c = [&] { s.m_p = &t_V; fg_May(); s.m_p = nullptr; }; try { c(); } catch (...) { } g_p = s.m_p; } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in the member 'm_p', which ca{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:146: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b16() { int *a[2] = {}; auto c = [&] { a[1] = &t_V; fg_May(); a[1] = nullptr; }; try { c(); } catch (...) { } g_p = a[1]; } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b17() { int *l = nullptr; int *k = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { k = l; } g_p = k; } // W copied in the handler
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b18() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); c(); } catch (...) { } g_p = l; } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b19() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&]() noexcept { c(); }; try { d(); } catch (...) { } g_p = l; } // C between, noexcept
void b20() noexcept { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (int) { } g_p = l; } // W a noexcept function with a handler
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b21() { int *l = nullptr; auto c = [&](int) { l = &t_V; fg_May(); l = nullptr; }; try { c(fg_I()); fg_May(); l = nullptr; } catch (...) { } g_p = l; } // W more after it
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b22() { int *l = &t_V; auto c = [&] { fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W thrown before the store
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void b23() { int *l = &t_V; auto c = [&]() noexcept { fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C? can't leave
void c01() { int *l = nullptr; try { auto g = g_OnScopeExit / [&] { l = &t_V; }; fg_May(); g.f_Clear(); } catch (...) { } g_p = l; } // W a guard inside the try runs while it unwinds
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c02() { int *l = nullptr; try { auto g = g_OnScopeExit / [&] { l = &t_V; }; g.f_Clear(); fg_May(); } catch (...) { } g_p = l; } // C cancelled first
void c03() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { fg_May(); g.f_Clear(); } catch (...) { } } g_p = l; } // W outside the try
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c04() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { { CThr x; } g.f_Clear(); } catch (...) { } } g_p = l; } // W a destructor before the cancel
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c05() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { fg_May(); if (fg_B()) fg_May(); g.f_Clear(); } catch (...) { } } g_p = l; } // W blocks between
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c06() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { fg_No(); g.f_Clear(); } catch (...) { } } g_p = l; } // C? nothing throws (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c07() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { try { fg_May(); } catch (int) { } g.f_Clear(); } catch (...) { } } g_p = l; } // W an inner try
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c08() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { fg_May(); g.f_Clear(); } catch (...) { g.f_Clear(); } } g_p = l; } // C cancelled in both (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c09() { int *l = nullptr; { auto g = g_OnScopeExit / [&] { l = &t_V; }; try { fg_May(); g.f_Clear(); } catch (...) { throw; } } g_p = l; } // C it leaves (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c10() { int *l = nullptr; try { auto g = g_OnScopeExit / [&] { l = &t_V; }; fg_May(); l = &g_V; } catch (...) { } g_p = l; } // W runs at the end too
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c11() { int *l = &t_V; try { auto g = g_OnScopeExit / [&] { l = nullptr; }; fg_May(); } catch (...) { } g_p = l; } // C the guard clears it on each way (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void c12() { int *l = nullptr; try { struct CG { int *&m_r; ~CG() { m_r = &t_V; } } g{l}; fg_May(); } catch (...) { } g_p = l; } // W a written destructor
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in what the expression refers{{.*}}
void d01() { int *l = nullptr; auto c = [&]() -> TCFuture<int> { l = &t_V; co_await fg_W(); l = nullptr; co_return 0; }; auto f = c(); g_p = l; } // W a coroutine that waits holds it (silent: a stated row)
void d02() { int *l = nullptr; auto c = [&]() -> TCFuture<int> { l = &t_V; fg_May(); l = nullptr; co_return 0; }; try { auto f = c(); } catch (...) { } g_p = l; } // ? a coroutine's exception goes to its promise
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void e01() { int *l = nullptr; auto c = [&] { try { l = &g_V; } catch (...) { } }; l = &t_V; c(); g_p = l; } // C nothing throws in it
void e02() { int *l = &t_V; try { l = &g_V; } catch (...) { } g_p = l; } // C its direct twin
void e03() { int *l = &t_V; auto c = [&] { try { l = &g_V; fg_May(); } catch (...) { } }; c(); g_p = l; } // C stored before anything throws
void e04() { int *l = &t_V; auto c = [&] { if (fg_B()) throw 1; l = &g_V; }; c(); g_p = l; } // C it returned (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void e05() { int *l = &t_V; auto c = [&] { try { fg_May(); } catch (...) { return; } l = &g_V; }; c(); g_p = l; } // W the handler returns
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void e06() { int *l = &t_V; auto c = [&] { try { fg_May(); } catch (...) { } l = &g_V; }; c(); g_p = l; } // C each way
void e07() { int *l = &t_V; auto c = [&] { while (fg_B()) { try { fg_May(); l = &g_V; break; } catch (...) { } } }; c(); g_p = l; } // W the loop can end
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void e08() { int *l = &t_V; auto c = [&] { for (;;) { try { fg_May(); l = &g_V; break; } catch (...) { } } }; c(); g_p = l; } // C it leaves by the break only
void e09() { int *l = &t_V; auto c = [&] { try { throw 1; l = &g_V; } catch (...) { } }; c(); g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void e10() { int *l = &t_V; auto c = [&] { try { fg_May(); } catch (int) { l = &g_V; } catch (...) { l = &g_V; } }; c(); g_p = l; } // W not when nothing throws
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
