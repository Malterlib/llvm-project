// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What can throw in default arguments, default member initializers and the rest of an array. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
struct CThT { CThT() noexcept; ~CThT() noexcept(false); int f_N() const noexcept; }; void fg_ByV(CThT _t) noexcept; void fg_DefT(int _n = CThT().f_N()) noexcept; struct CCp { CCp() noexcept; CCp(CCp const &); ~CCp(); int m_n; }; struct CHasCp { CCp m_a; int m_n; }; struct CEq { bool operator == (CEq const &) const; }; struct CVb { virtual void f() noexcept; void g(); }; template <bool b> void fg_Cond() noexcept(b); template <typename T> void fg_CondT(T const &_t) noexcept(noexcept(T(_t))); struct CImp { CThT m_t; }; struct CImpB : CThT { }; struct CWr { CThT m_t; ~CWr() { } }; struct CWrN { CThT m_t; ~CWrN() noexcept { } }; struct CVirD { virtual ~CVirD(); }; struct CUndf; inline void *operator new(decltype(sizeof(0)), void *p) noexcept { return p; } using FNo = void () noexcept; using FMay = void (); extern FNo &g_rNo; extern FMay &g_rMay; __attribute__((nothrow)) void fg_NoA(); extern "C" void fg_C(); void fg_Old() throw(); struct CNtAg { int m_n; CNtAg() = default; }; struct CConv { operator int () const noexcept; explicit operator bool () const; }; struct CItq2 { int *m_p; int &operator * () const noexcept; CItq2 &operator ++ () noexcept; bool operator != (CItq2 const &) const noexcept; }; struct CRg { CItq2 begin() const; CItq2 end() const noexcept; }; struct CRgN { CItq2 begin() const noexcept; CItq2 end() const noexcept; }; struct CRgI { struct It { int *m_p; int &operator * () const noexcept; It &operator ++ (); bool operator != (It const &) const noexcept; }; It begin() const noexcept; It end() const noexcept; }; struct CDl { void operator delete (void *) noexcept(false); int m_n; }; struct CNwN { static void *operator new (decltype(sizeof(0))) noexcept; int m_n; }; struct CNwC { CNwC(); static void *operator new (decltype(sizeof(0))) noexcept; }; struct CAgA { CAg m_a[2]; }; struct CAgO { CAg m_a; int m_n; }; int fg_IN() noexcept; struct CAgN { int m_a = fg_IN(); int m_b; }; void fg_ArgM(int, int = fg_I()) noexcept; void fg_DefD(int _n = fg_IN()) noexcept; extern int &g_rI; struct CMf { void f_No() noexcept; void f_May(); }; extern void (CMf::*g_pmNo)() noexcept; extern void (CMf::*g_pmMay)(); extern CMf g_Mf; enum class EE { a }; struct CTc { CTc(int) ; }; void fg_Tc(CTc const &) noexcept; struct COvl { void operator , (int); int operator + (int) const; COvl &operator = (int); int operator [] (int) const; COvl *operator -> (); void f() noexcept; void operator () () noexcept; }; extern COvl g_Ov;
extern bool g_b9; int *fg_New9(); namespace std { class type_info; }
struct CAg3 { CAg m_x[2]; int m_i = 1; }; struct CAgT { int m_n = CThT().f_N(); int m_b; }; struct CAgR { CThT const &m_r = CThT(); int m_b; }; struct CAgS { int m_n = sizeof(fg_I()); int m_k = noexcept(fg_I()); int m_b; }; struct CAgL { int (*m_f)() = [] { return fg_I(); }; int m_b; }; struct CAgC { int m_z = [n = fg_I()] { return n; }.operator()(); int m_b; }; void fg_Sz(int _n = sizeof(fg_I()), bool _b = noexcept(fg_May())) noexcept; void fg_Nest(CAg _a = CAg{}) noexcept; void fg_NestA(CAg3 const &_a = {}) noexcept; void fg_Lam(int _n = [] { return 1; }()) noexcept; void fg_LamN(int _n = []() noexcept { return 1; }()) noexcept; struct CMi { int m_a = fg_I(); CMi() noexcept { } }; struct CMt { int m_a = fg_I(); CMt() { } }; struct CZit { CAg m_a[3]; }; struct CPar { CAg m_a; int m_b; }; template <typename T> void fg_TD(T _t = T{}) noexcept; template <typename T> struct TCAg { T m_a = T(fg_I()); int m_b; }; void fg_Arr(int const (&_a)[3] = {1, 2}) noexcept; struct CNoAg { int m_a = 1; int m_b; };  struct CDy { ~CDy() noexcept(false); }; struct CAgD { CDy m_d; int m_b; }; void fg_SE(int _n = [] { return fg_I(); }()) noexcept; void fg_TI(void const *_p = &typeid(int)) noexcept; void fg_Con(int _n = true ? 1 : fg_I()) noexcept; void fg_Two(int _a = fg_I(), int _b = 2) noexcept; void fg_Two2(int _a = 1, int _b = fg_I()) noexcept; struct CSl { static int g(int _b = fg_I()) noexcept; static int f(int _a = g()) noexcept; static int k(int _b = 1) noexcept; static int m(int _a = k()) noexcept; }; void fg_TmpN(CNoCt const &_c = CNoCt()) noexcept; void fg_CC(CDy _d = CDy()) noexcept; struct CUs { CUs(int = fg_I()) noexcept; int m_n; }; struct CAgU { CUs m_u[2]; int m_b; };
bool fg_B9n() noexcept;
void t01() { int *l = &t_V; try { CAg a[3]{{1, 2}}; l = &g_V; } catch (...) { } g_p = l; } // W the rest
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t02() { int *l = &t_V; try { CAg a[2][2] = {}; l = &g_V; } catch (...) { } g_p = l; } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t03() { int *l = &t_V; try { CAg3 a{}; l = &g_V; } catch (...) { } g_p = l; } // W a member array
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t04() { int *l = &t_V; try { CAg3 a[2]{{}}; l = &g_V; } catch (...) { } g_p = l; } // W arrays of arrays
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t05() { int *l = &t_V; try { CAg a[2](CAg{1, 1}); l = &g_V; } catch (...) { } g_p = l; } // W parens, the rest
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t06() { int *l = &t_V; try { CPar a[2]({{1}, 2}); l = &g_V; } catch (...) { } g_p = l; } // W parens, nested
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t07() { int *l = &t_V; try { CZit a(CZit{}); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t08() { int *l = &t_V; try { CNoAg a[4] = {}; l = &g_V; } catch (...) { } g_p = l; } // C numbers
void t09() { int *l = &t_V; try { int a[4] = {1}; l = &g_V; } catch (...) { } g_p = l; } // C numbers
void t10() { int *l = &t_V; try { CThT a[2]; l = &g_V; } catch (...) { } g_p = l; } // ? an array whose end throws after
void t11() { int *l = &t_V; try { CAgT a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // W a temporary in a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t12() { int *l = &t_V; try { CAgT a[2]{}; l = &g_V; } catch (...) { } g_p = l; } // W in a filler
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t13() { int *l = &t_V; try { CAgR a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // ? extended
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t14() { int *l = &t_V; try { CAgS a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // C unevaluated
void t15() { int *l = &t_V; try { CAgS a[2]{}; l = &g_V; } catch (...) { } g_p = l; } // C unevaluated, a filler
void t16() { int *l = &t_V; try { CAgL a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // C a closure isn't run
void t17() { int *l = &t_V; try { CAgC a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // W a capture
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t18() { int *l = &t_V; try { fg_Sz(); l = &g_V; } catch (...) { } g_p = l; } // C unevaluated
void t19() { int *l = &t_V; try { fg_Nest(); l = &g_V; } catch (...) { } g_p = l; } // W a list in a default
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t20() { int *l = &t_V; try { fg_NestA(); l = &g_V; } catch (...) { } g_p = l; } // W a filler in a default
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t21() { int *l = &t_V; try { fg_Lam(); l = &g_V; } catch (...) { } g_p = l; } // W a closure called
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t22() { int *l = &t_V; try { fg_LamN(); l = &g_V; } catch (...) { } g_p = l; } // C a noexcept closure called
void t23() { int *l = &t_V; try { CMi a; l = &g_V; } catch (...) { } g_p = l; } // C a noexcept constructor
void t24() { int *l = &t_V; try { CMt a; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t25() { int *l = &t_V; try { fg_TD<CAg>(); l = &g_V; } catch (...) { } g_p = l; } // W a template's
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t26() { int *l = &t_V; try { fg_TD<int>(); l = &g_V; } catch (...) { } g_p = l; } // C a template's
void t27() { int *l = &t_V; try { TCAg<int> a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // W a class template's
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t28() { int *l = &t_V; try { fg_Arr(); l = &g_V; } catch (...) { } g_p = l; } // C an array of numbers
void t29() { int *l = &t_V; try { fg_SE(); l = &g_V; } catch (...) { } g_p = l; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t30() { int *l = &t_V; try { fg_TI(); l = &g_V; } catch (...) { } g_p = l; } // C? typeid of a type (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t31() { int *l = &t_V; try { fg_Con(); l = &g_V; } catch (...) { } g_p = l; } // ? not chosen
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t32() { int *l = &t_V; try { fg_Two(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t33() { int *l = &t_V; try { fg_Two(1); l = &g_V; } catch (...) { } g_p = l; } // C the second only
void t34() { int *l = &t_V; try { fg_Two2(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t35() { int *l = &t_V; try { fg_Two2(1, 2); l = &g_V; } catch (...) { } g_p = l; } // C none used
void t36() { int *l = &t_V; try { CSl::f(); l = &g_V; } catch (...) { } g_p = l; } // W a default of a default
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t37() { int *l = &t_V; try { CSl::m(); l = &g_V; } catch (...) { } g_p = l; } // C
void t38() { int *l = &t_V; try { CSl::m(); CSl::f(); l = &g_V; } catch (...) { } g_p = l; } // W after one that can't
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t39() { int *l = &t_V; try { fg_TmpN(); l = &g_V; } catch (...) { } g_p = l; } // C
void t40() { int *l = &t_V; try { fg_CC(); l = &g_V; } catch (...) { } g_p = l; } // W a parameter from a default
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t41() { int *l = &t_V; try { CAgU a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // W a constructor's default in a list
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t42() { int *l = &t_V; try { CAgU a[2]{}; l = &g_V; } catch (...) { } g_p = l; } // W in a filler
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t43() { int *l = &t_V; try { static CAg a[2]{}; l = &g_V; } catch (...) { } g_p = l; } // ? a static
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t44() { int *l = &t_V; try { auto c = [] { CAg a[2]{}; };  l = &g_V; } catch (...) { } g_p = l; } // C not run
void t45() { int *l = &t_V; try { auto f = [a = CAg{}] { }; l = &g_V; } catch (...) { } g_p = l; } // W a capture
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t46() { int *l = &t_V; try { (void)sizeof(CAg{}); l = &g_V; } catch (...) { } g_p = l; } // C
void t47() { int *l = &t_V; try { for (int i = CAg{}.m_b; i < 0; ++i) { } l = &g_V; } catch (...) { } g_p = l; } // ? 
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t48() { int *l = &t_V; try { CAg *q = (CAg[2]){}; l = &g_V; } catch (...) { } g_p = l; } // W a compound literal
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t49() { int *l = &t_V; try { struct CLoc { int m_a = fg_I(); } a[2]{}; l = &g_V; } catch (...) { } g_p = l; } // W a local class
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t50() { int *l = &t_V; try { int n = CAg{}.m_b; l = &g_V; } catch (...) { } g_p = l; } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t51() { int *l = &t_V; try { CAg a = fg_B9n() ? CAg{} : CAg{1, 1}; l = &g_V; } catch (...) { } g_p = l; } // W one way
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
struct CC1 { int m_i = CThT().f_N(); CAg m_a[2]{}; CC1() { } };
void t91() { int *l = &t_V; auto c = [&] { try { CAg a[2]{}; l = &g_V; } catch (...) { } }; c(); g_p = l; } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void t92() { int *l = &t_V; auto c = [&] { try { fg_DefT(); l = &g_V; } catch (...) { } }; c(); g_p = l; } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
