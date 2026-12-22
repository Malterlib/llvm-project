// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What a closure leaves by an exception, where it or a copy of it is called in another. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
template <typename F> void fg_Apply(F &&_f) { _f(); } inline TCFunction<void ()> g_fF; namespace std { template <typename F> void invoke9(F &&_f) { _f(); } }
void p01() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [c]() mutable { c(); }; d(); } catch (...) { } g_p = l; } // W by copy, mutable
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p02() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [c2 = c] { c2(); }; d(); } catch (...) { } g_p = l; } // W an init capture by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p03() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto &r = c; auto d = [r] { r(); }; d(); } catch (...) { } g_p = l; } // W a copy by a name
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p04() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto const &r = c; auto d = [r] { r(); }; d(); } catch (...) { } g_p = l; } // W a copy by a const name
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p05() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [=] { c(); }; d(); } catch (...) { } g_p = l; } // W by default copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:141: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p06() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto e = c; auto d = [e] { e(); }; d(); } catch (...) { } g_p = l; } // W a copy of a copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p07() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto e = c; auto d = [&e] { e(); }; d(); } catch (...) { } g_p = l; } // W a copy by reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p08() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto e = c; e(); }; d(); } catch (...) { } g_p = l; } // W copied in it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p09() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto e = [c] { c(); }; e(); }; d(); } catch (...) { } g_p = l; } // W captured by copy in an inner one
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p10() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto e = [&] { try { c(); } catch (...) { l = nullptr; } }; e(); }; d(); } catch (...) { } g_p = l; } // C inner clears (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:201: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p11() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { struct CS { decltype(c) f; } s{c}; auto d = [s] { s.f(); }; d(); } catch (...) { } g_p = l; } // W in a class by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p12() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { struct CS { decltype(c) f; } s{c}; auto d = [&s] { s.f(); }; d(); } catch (...) { } g_p = l; } // W in a class by reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:179: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p13() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { decltype(c) a[1] = {c}; auto d = [a] { a[0](); }; d(); } catch (...) { } g_p = l; } // W in an array by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p14() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto *p = &c; auto d = [p] { (*p)(); }; d(); } catch (...) { } g_p = l; } // W a pointer by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p15() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto *p = &c; auto d = [&] { (*p)(); }; d(); } catch (...) { } g_p = l; } // W a pointer by reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p16() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [f = TCFunction<void ()>(c)] { f(); }; d(); } catch (...) { } g_p = l; } // W a function object by copy
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p17() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { TCFunction<void ()> f = c; auto d = [&] { f(); }; d(); } catch (...) { } g_p = l; } // W a function object by reference
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p18() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { TCFunction<void ()> f = c; auto d = [f] { f(); }; d(); } catch (...) { } g_p = l; } // W a function object captured
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p19() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [c] { try { c(); } catch (...) { } }; d(); } catch (...) { } g_p = l; } // ? caught, by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p20() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [c, &l] { try { c(); } catch (...) { l = nullptr; } }; d(); } catch (...) { } g_p = l; } // ? cleared, by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:182: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p21() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](decltype(c) x) { x(); }; d(c); } catch (...) { } g_p = l; } // W a parameter by value
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p22() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&](decltype(c) &x) { x(); }; d(c); } catch (...) { } g_p = l; } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p23() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { return c; }; d()(); } catch (...) { } g_p = l; } // W given back by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:148: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p24() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&]() -> auto & { return c; }; d()(); } catch (...) { } g_p = l; } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p25() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { decltype(auto) r = (c); r.operator()(); }; d(); } catch (...) { } g_p = l; } // W by operator()
// CHECK-MESSAGES: :[[@LINE-1]]:176: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p26() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { c.operator()(); }; d(); } catch (...) { } g_p = l; } // W by its operator
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p27() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { (fg_B() ? c : c)(); }; d(); } catch (...) { } g_p = l; } // W of two
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p28() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { auto m = &decltype(c)::operator(); (c.*m)(); }; d(); } catch (...) { } g_p = l; } // W by a member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:181: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p29() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto g = [&] { try { c(); } catch (...) { l = nullptr; } }; auto d = [c, &g] { g(); c(); }; d(); } catch (...) { } g_p = l; } // W by reference and by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:210: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p30() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto g = [&] { try { c(); } catch (...) { l = nullptr; } }; auto d = [&g] { g(); }; d(); } catch (...) { } g_p = l; } // C cleared two deep
void p31() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { if (!fg_B()) return; c(); }; auto e = [d] { d(); }; e(); } catch (...) { } g_p = l; } // W the outer by copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:185: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p32() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto x = [n = 1] { }; auto d = [&, x] { try { c(); } catch (...) { l = nullptr; } }; d(); } catch (...) { } g_p = l; } // C another by copy, cleared
void p33() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { auto d = [&] { switch (0) { default: c(); } }; d(); } catch (...) { } g_p = l; } // W in a switch
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void p34() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { struct CS { decltype(c) &f; void g() { f(); } } s{c}; auto d = [&] { s.g(); }; d(); } catch (...) { } g_p = l; } // W by a class of a reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'l', which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:197: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
