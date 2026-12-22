// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What a closure leaves by an exception, where another closure runs it. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
template <typename F> void fg_Apply(F &&_f) { _f(); } inline TCFunction<void ()> g_fF; namespace std { template <typename F> void invoke9(F &&_f) { _f(); } }
void q01() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c(); }; CRunner().f_Run(d); } catch (...) { } g_p = l; } // W by a runner
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q02() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { CRunner().f_Run([&] { c(); }); } catch (...) { } g_p = l; } // W by a runner in place
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q03() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c(); }; TCFunction<void ()> f = d; f(); } catch (...) { } g_p = l; } // W by a function object
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q04() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c(); }; auto e = d; e(); } catch (...) { } g_p = l; } // W a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q05() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](auto) { c(); }; d(1); } catch (...) { } g_p = l; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q06() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](auto) { c(); }; d(1); d('a'); } catch (...) { } g_p = l; } // W generic, two
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q07() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { [&] { c(); }(); }; d(); } catch (...) { } g_p = l; } // W nested in place
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q08() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto e = [&] { c(); }; e(); }; d(); } catch (...) { } g_p = l; } // W nested, named
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q09() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto &r = c; r(); }; d(); } catch (...) { } g_p = l; } // W by a name
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q10() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&r = c] { r(); }; d(); } catch (...) { } g_p = l; } // W by an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q11() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [p = &c] { (*p)(); }; d(); } catch (...) { } g_p = l; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q12() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [c] { c(); }; d(); } catch (...) { } g_p = l; } // W captured by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:141: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q13() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { CRunner().f_Run(c); }; d(); } catch (...) { } g_p = l; } // W given in it
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q14() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { fg_Apply(c); }; d(); } catch (...) { } g_p = l; } // W given to a seen function in it
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q15() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (int) { } }; d(); } catch (...) { } g_p = l; } // W one type caught
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q16() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { throw; } }; d(); } catch (...) { } g_p = l; } // W rethrown
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q17() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { if (fg_B()) c(); }; d(); } catch (...) { } g_p = l; } // W on a way
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q18() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { for (;;) c(); }; d(); } catch (...) { } g_p = l; } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q19() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c(); }; auto e = [&] { d(); }; auto f = [&] { e(); }; f(); } catch (...) { } g_p = l; } // W three
// CHECK-MESSAGES: :[[@LINE-1]]:187: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q20() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { } }; d(); } catch (...) { } g_p = l; } // ? caught, l keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q21() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; d(); c(); } catch (...) { } g_p = l; } // W and called itself
// CHECK-MESSAGES: :[[@LINE-1]]:183: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q22() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; d(); } catch (...) { } g_p = l; } // C cleared
void q23() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&]() noexcept { c(); }; d(); } catch (...) { } g_p = l; } // C noexcept
void q24() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; auto e = [&] { c(); }; d(); e(); } catch (...) { } g_p = l; } // W the other lets it through
// CHECK-MESSAGES: :[[@LINE-1]]:206: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q25() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; g_fF = d; d(); } catch (...) { } g_p = l; } // ? it escapes too
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:188: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q26() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { l = nullptr; fg_May(); } }; d(); } catch (...) { } g_p = l; } // C cleared, then thrown
void q27() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { try { c(); } catch (...) { fg_May(); l = nullptr; } }; d(); } catch (...) { } g_p = l; } // W thrown before it clears
// CHECK-MESSAGES: :[[@LINE-1]]:188: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q28() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { std::invoke9(c); } catch (...) { } g_p = l; } // W by a seen function
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q29() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c(); }; fg_Apply(d); } catch (...) { } g_p = l; } // W given to a seen function
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q30() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&]() -> int { c(); return 1; }; int n = d(); (void)n; } catch (...) { } g_p = l; } // W a result
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q31() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { struct S { decltype(c) &m_r; void f() { m_r(); } } s{c}; s.f(); } catch (...) { } g_p = l; } // W by a class
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:177: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q32() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](auto &_f) { _f(); }; d(c); } catch (...) { } g_p = l; } // W given to a closure
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void q33() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](auto &_f) { try { _f(); } catch (...) { l = nullptr; } }; d(c); } catch (...) { } g_p = l; } // ? given to a closure that clears
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
