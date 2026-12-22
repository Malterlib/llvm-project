// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What can throw, each kind by its declaration, and closures that can not leave a value behind. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
void a01() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a call
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a02() { int *l = nullptr; auto c = [&] { l = &t_V; fg_No(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void a03() { int *l = nullptr; auto c = [&] { l = &t_V; CCt x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a04() { int *l = nullptr; auto c = [&] { l = &t_V; CNoCt x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void a05() { int *l = nullptr; auto c = [&] { l = &t_V; { CThr x; }; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a destructor that can throw
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a06(CThr *_p) { int *l = nullptr; auto c = [&] { l = &t_V; delete _p; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W delete of one
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a07() { int *l = nullptr; auto c = [&] { l = &t_V; new int; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W new
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a08(CPol &_r) { int *l = nullptr; auto c = [&] { l = &t_V; (void)dynamic_cast<CPd &>(_r); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a cast that can fail
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a09(CPol *_p) { int *l = nullptr; auto c = [&] { l = &t_V; (void)dynamic_cast<CPd *>(_p); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a pointer cast
void a10() { int *l = nullptr; auto c = [&] { l = &t_V; g_pf(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a pointer to a function
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a11() { int *l = nullptr; auto c = [&] { l = &t_V; g_pfn(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a noexcept one
void a12() { int *l = nullptr; auto c = [&] { l = &t_V; fg_Def(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a default argument that can throw
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a13() { int *l = nullptr; auto c = [&] { l = &t_V; CDa x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W of a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a14() { int *l = nullptr; auto c = [&] { l = &t_V; CAg x{.m_b = 1}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a15() { int *l = nullptr; auto c = [&] { l = &t_V; CIn2 x(1); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an inherited constructor
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a16() { int *l = nullptr; auto c = [&] { l = &t_V; (void)new CNew; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W its own new
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a17() { int *l = nullptr; auto c = [&] { l = &t_V; int n = CCnv(); (void)n; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a conversion
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a18() { int *l = nullptr; auto c = [&] { l = &t_V; (void)1.0_x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a literal
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a19() { int *l = nullptr; auto c = [&] { l = &t_V; { CMbr x; }; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a member's destructor
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a20() { int *l = nullptr; auto c = [&] { l = &t_V; throw 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a21() { int *l = nullptr; auto c = [&] { l = &t_V; [] { fg_May(); }(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a22() { int *l = nullptr; auto c = [&] { l = &t_V; []() noexcept { fg_May(); }(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void a23() { int *l = nullptr; auto c = [&] { l = &t_V; int a[2] = {1, fg_I()}; (void)a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W in a list
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a24() { int *l = nullptr; auto c = [&] { l = &t_V; if (fg_B()) return; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W returns with it
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a25() { int *l = nullptr; auto c = [&] { l = &t_V; g_V = 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a store
void a26(int *_p) { int *l = nullptr; auto c = [&] { l = &t_V; _p[0] = 2; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void a27() { int *l = nullptr; auto c = [&] { l = &t_V; static CCt s; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void a28() { int *l = nullptr; auto c = [&] { l = &t_V; CCt a[2]; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}

void g01() { int *l = &t_V; try { l = &g_V; fg_May(); } catch (...) { } g_p = l; } // C direct twin of e03
void g02() { int *l = &t_V; auto c = [&] { try { fg_No(); l = &g_V; } catch (...) { } }; c(); g_p = l; } // C what stands before doesn't throw
void g03() { int *l = &t_V; try { fg_No(); l = &g_V; } catch (...) { } g_p = l; } // C its direct twin
void g04() { int *l = nullptr; auto c = [&]() noexcept { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { c(); }; try { d(); } catch (...) { } g_p = l; } // C the inner one noexcept
void g05() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; try { d(); } catch (...) { } g_p = l; } // C the one between catches and clears
void g06() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { try { c(); } catch (...) { l = nullptr; } }; d(); g_p = l; } // C the same, no outer try
void g07() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { c(); fg_May(); }; d(); g_p = l; } // C returned
void g08() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } l = nullptr; g_p = l; } // C cleared after
void g09() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); l = &g_V; } catch (...) { l = &g_V; } g_p = l; } // C each way
void g10() { int *l = nullptr; auto c = [&] { l = &t_V; g_p = nullptr; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C only stores
void g11() { int *l = nullptr; auto c = [&] { l = &t_V; int k = *l; g_V = k; l = nullptr; }; try { c(); fg_May(); } catch (...) { } g_p = l; } // C reads and stores
void g12() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); l = nullptr; } catch (...) { l = nullptr; } }; c(); g_p = l; } // C cleared on both ways
void g13() { int *l = &t_V; auto c = [&] { try { fg_May(); } catch (...) { } l = nullptr; }; c(); g_p = l; } // C after the try
