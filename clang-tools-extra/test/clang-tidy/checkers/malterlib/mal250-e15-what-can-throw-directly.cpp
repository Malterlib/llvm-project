// RUN: %check_clang_tidy -std=c++23 %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -nostdinc++ -I %S/Inputs

// What can throw, each written in a try before a store. (silent: a stated row)
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
struct CThT { CThT() noexcept; ~CThT() noexcept(false); int f_N() const noexcept; }; void fg_ByV(CThT _t) noexcept; void fg_DefT(int _n = CThT().f_N()) noexcept; struct CCp { CCp() noexcept; CCp(CCp const &); ~CCp(); int m_n; }; struct CHasCp { CCp m_a; int m_n; }; struct CEq { bool operator == (CEq const &) const; }; struct CVb { virtual void f() noexcept; void g(); }; template <bool b> void fg_Cond() noexcept(b); template <typename T> void fg_CondT(T const &_t) noexcept(noexcept(T(_t))); struct CImp { CThT m_t; }; struct CImpB : CThT { }; struct CWr { CThT m_t; ~CWr() { } }; struct CWrN { CThT m_t; ~CWrN() noexcept { } }; struct CVirD { virtual ~CVirD(); }; struct CUndf; inline void *operator new(decltype(sizeof(0)), void *p) noexcept { return p; } using FNo = void () noexcept; using FMay = void (); extern FNo &g_rNo; extern FMay &g_rMay; __attribute__((nothrow)) void fg_NoA(); extern "C" void fg_C(); void fg_Old() throw(); struct CNtAg { int m_n; CNtAg() = default; }; struct CConv { operator int () const noexcept; explicit operator bool () const; }; struct CIt { int *m_p; int &operator * () const noexcept; CIt &operator ++ () noexcept; bool operator != (CIt const &) const noexcept; }; struct CRg { CIt begin() const; CIt end() const noexcept; }; struct CRgN { CIt begin() const noexcept; CIt end() const noexcept; }; struct CRgI { struct It { int *m_p; int &operator * () const noexcept; It &operator ++ (); bool operator != (It const &) const noexcept; }; It begin() const noexcept; It end() const noexcept; }; struct CDl { void operator delete (void *) noexcept(false); int m_n; }; struct CNwN { static void *operator new (decltype(sizeof(0))) noexcept; int m_n; }; struct CNwC { CNwC(); static void *operator new (decltype(sizeof(0))) noexcept; }; struct CAgA { CAg m_a[2]; }; struct CAgO { CAg m_a; int m_n; }; int fg_IN() noexcept; struct CAgN { int m_a = fg_IN(); int m_b; }; void fg_ArgM(int, int = fg_I()) noexcept; void fg_DefD(int _n = fg_IN()) noexcept; extern int &g_rI; struct CMf { void f_No() noexcept; void f_May(); }; extern void (CMf::*g_pmNo)() noexcept; extern void (CMf::*g_pmMay)(); extern CMf g_Mf; enum class EE { a }; struct CTc { CTc(int) ; }; void fg_Tc(CTc const &) noexcept; struct COvl { void operator , (int); int operator + (int) const; COvl &operator = (int); int operator [] (int) const; COvl *operator -> (); void f() noexcept; void operator () () noexcept; }; extern COvl g_Ov;
extern bool g_b9; int *fg_New9(); namespace std { class type_info; }
void d001(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_May(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d002(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_No(); l = &g_V; } catch (...) { } g_p = l; } // C
void d003(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_ByV(CThT()); l = &g_V; } catch (...) { } g_p = l; } // W a parameter whose end throws
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d004(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CThT t; fg_ByV(t); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d005(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_DefT(); l = &g_V; } catch (...) { } g_p = l; } // W a default whose temporary throws as it ends
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d006(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_ArgM(1); l = &g_V; } catch (...) { } g_p = l; } // W a default after an argument
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d007(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_DefD(); l = &g_V; } catch (...) { } g_p = l; } // C a noexcept default
void d008(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAg a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // W a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d009(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAg a[2] = {}; l = &g_V; } catch (...) { } g_p = l; } // W in an array filler
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d010(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAg a[2]{{.m_b = 1}}; l = &g_V; } catch (...) { } g_p = l; } // W in an array, some given
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d011(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAgA a{}; l = &g_V; } catch (...) { } g_p = l; } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d012(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAgO a{{}, 1}; l = &g_V; } catch (...) { } g_p = l; } // W nested in a list
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d013(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAgN a{.m_b = 1}; l = &g_V; } catch (...) { } g_p = l; } // C a noexcept one
void d014(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { auto *p = new CAg{}; (void)p; l = &g_V; } catch (...) { } g_p = l; } // W with new
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d015(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CAg a = CAg(); l = &g_V; } catch (...) { } g_p = l; } // W value made
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d016(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)CAg{}.m_b; l = &g_V; } catch (...) { } g_p = l; } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d017(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int n = CCp().m_n; (void)n; l = &g_V; } catch (...) { } g_p = l; } // C? noexcept constructor
void d018(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a; CCp b = a; l = &g_V; } catch (...) { } g_p = l; } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d019(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CHasCp a{}; CHasCp b = a; l = &g_V; } catch (...) { } g_p = l; } // W a copy by the compiler
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d020(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a[2]; auto [x, y] = a; (void)x; l = &g_V; } catch (...) { } g_p = l; } // W an array copied
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d021(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a; auto q9 = [a] { }; (void)q9; l = &g_V; } catch (...) { } g_p = l; } // W a capture by copy
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d022(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a; auto q9 = [b = a] { }; (void)q9; l = &g_V; } catch (...) { } g_p = l; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:182: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d023(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a[2]; auto q9 = [a] { (void)a; }; (void)q9; l = &g_V; } catch (...) { } g_p = l; } // W an array captured
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d024(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { auto q9 = [n = fg_I()] { return n; }; (void)q9; l = &g_V; } catch (...) { } g_p = l; } // W a call in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d025(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { auto q9 = [&] { fg_May(); }; (void)q9; l = &g_V; } catch (...) { } g_p = l; } // C made, not run
void d026(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { ({ fg_May(); }); l = &g_V; } catch (...) { } g_p = l; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d027(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int n = ({ int k = fg_I(); k; }); (void)n; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:185: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d028(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)__builtin_choose_expr(1, fg_I(), 0); l = &g_V; } catch (...) { } g_p = l; } // W chosen
// CHECK-MESSAGES: :[[@LINE-1]]:185: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d029(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)_Generic(0, int: fg_I(), default: 0); l = &g_V; } catch (...) { } g_p = l; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:186: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d030(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)sizeof(fg_I()); l = &g_V; } catch (...) { } g_p = l; } // C unevaluated
void d031(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)noexcept(fg_I()); l = &g_V; } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d032(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CEq a, b; (void)(a != b); l = &g_V; } catch (...) { } g_p = l; } // W rewritten
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d033(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CEq a, b; (void)(a == b); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d034(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CVb v; v.f(); l = &g_V; } catch (...) { } g_p = l; } // C a virtual noexcept
void d035(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { extern CVb &g_rVb; g_rVb.f(); l = &g_V; } catch (...) { } g_p = l; } // C
void d036(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_Cond<true>(); l = &g_V; } catch (...) { } g_p = l; } // C
void d037(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_Cond<false>(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d038(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_CondT(1); l = &g_V; } catch (...) { } g_p = l; } // C
void d039(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CCp a; fg_CondT(a); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d040(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CImp a{}; } l = &g_V; } catch (...) { } g_p = l; } // W a member can
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d041(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CImpB a{}; } l = &g_V; } catch (...) { } g_p = l; } // W a base can
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d042(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CWr a{}; } l = &g_V; } catch (...) { } g_p = l; } // W a written one, by its member
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d043(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CWrN a{}; } l = &g_V; } catch (...) { } g_p = l; } // C noexcept
void d044(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CImp a[2]{}; } l = &g_V; } catch (...) { } g_p = l; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d045(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CImp const &r = CImp(); (void)r; l = &g_V; } catch (...) { } g_p = l; } // ? extended past the try
void d046(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { { CImp const &r = CImp(); (void)r; } l = &g_V; } catch (...) { } g_p = l; } // W an extended temporary ends
// CHECK-MESSAGES: :[[@LINE-1]]:179: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d047(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)CImp(); l = &g_V; } catch (...) { } g_p = l; } // W a temporary ends
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d048(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_b9 ? (void)CImp() : (void)0; l = &g_V; } catch (...) { } g_p = l; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d049(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_rNo(); l = &g_V; } catch (...) { } g_p = l; } // C
void d050(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_rMay(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d051(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_NoA(); l = &g_V; } catch (...) { } g_p = l; } // C by the attribute
void d052(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_C(); l = &g_V; } catch (...) { } g_p = l; } // W a C function
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d053(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_Old(); l = &g_V; } catch (...) { } g_p = l; } // C throw()
void d054(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (g_Mf.*g_pmNo)(); l = &g_V; } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d055(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (g_Mf.*g_pmMay)(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d056(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Mf.f_No(); l = &g_V; } catch (...) { } g_p = l; } // C
void d057(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CNtAg a; (void)a; l = &g_V; } catch (...) { } g_p = l; } // C
void d058(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int n = CConv(); (void)n; l = &g_V; } catch (...) { } g_p = l; } // C
void d059(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { if (CConv()) { } l = &g_V; } catch (...) { } g_p = l; } // W a conversion to bool
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d060(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { for (int x : CRg()) (void)x; l = &g_V; } catch (...) { } g_p = l; } // W begin
// CHECK-MESSAGES: :[[@LINE-1]]:171: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d061(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { for (int x : CRgN()) (void)x; l = &g_V; } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d062(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { for (int x : CRgI()) (void)x; l = &g_V; } catch (...) { } g_p = l; } // W its step
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d063(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { delete _pV; l = &g_V; } catch (...) { } g_p = l; } // C a virtual destructor
void d064(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { delete _pU; l = &g_V; } catch (...) { } g_p = l; } // W? undefined class
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d065(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { delete _pD; l = &g_V; } catch (...) { } g_p = l; } // W its operator
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d066(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { delete [] _pT; l = &g_V; } catch (...) { } g_p = l; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d067(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { _pT->~CThT(); l = &g_V; } catch (...) { } g_p = l; } // W called
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d068(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { _pV->~CVirD(); l = &g_V; } catch (...) { } g_p = l; } // C called
void d069(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { new CNwN; l = &g_V; } catch (...) { } g_p = l; } // ? new is taken to throw
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d070(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { new CNwC; l = &g_V; } catch (...) { } g_p = l; } // W its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d071(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int *p = new (_pI) int(1); (void)p; l = &g_V; } catch (...) { } g_p = l; } // ? placement
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d072(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { throw 1; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d073(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)typeid(*_pV); l = &g_V; } catch (...) { } g_p = l; } // W? null
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d074(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)dynamic_cast<CPd &>(*_pP); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d075(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { fg_Tc(1); l = &g_V; } catch (...) { } g_p = l; } // W a conversion by a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d076(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov + 1; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d077(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov = 1; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d078(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov[1]; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d079(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov->f(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d080(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov, 1; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d081(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_Ov(); l = &g_V; } catch (...) { } g_p = l; } // C
void d082(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_V += 1; ++g_V; g_V = g_V ? 1 : 2; l = &g_V; } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d083(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { g_V = g_V / _n; l = &g_V; } catch (...) { } g_p = l; } // C
void d084(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int k = static_cast<int>(1.5); (void)k; l = &g_V; } catch (...) { } g_p = l; } // C
void d085(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { switch (fg_I()) { case 1: break; } l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d086(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { while (fg_B()) { } l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d087(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { if (int n = fg_I(); n) { } l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d088(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { static CCt s; (void)s; l = &g_V; } catch (...) { } g_p = l; } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d089(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { static int s = fg_I(); (void)s; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d090(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int a[2] = {fg_IN(), 1}; (void)a; l = &g_V; } catch (...) { } g_p = l; } // C
void d091(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int a[2] = {fg_I(), 1}; (void)a; l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d092(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { ^{ fg_May(); }(); l = &g_V; } catch (...) { } g_p = l; } // W a block
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d093(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { __builtin_memset(&g_V, 0, 4); l = &g_V; } catch (...) { } g_p = l; } // C
void d094(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int v[_n]; (void)v; l = &g_V; } catch (...) { } g_p = l; } // C
void d095(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { int v[fg_I()]; (void)v; l = &g_V; } catch (...) { } g_p = l; } // W a length
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d096(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)sizeof(int[fg_I()]); l = &g_V; } catch (...) { } g_p = l; } // W? a length
// CHECK-MESSAGES: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d097(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { goto x; x:; l = &g_V; } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void d098(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { CThr t; l = &g_V; } catch (...) { } g_p = l; } // ? its end is after the store
void d099(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = &t_V; try { (void)*fg_New9(); l = &g_V; } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
