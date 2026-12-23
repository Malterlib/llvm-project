// RUN: %check_clang_tidy -std=c++23 %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -nostdinc++ -I %S/Inputs

// The same in a closure, which is called in a try.
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; int *g_q; void fg_May(); void fg_No() noexcept; int fg_I(); bool fg_B(); TCFuture<int> fg_W(); struct CThr { ~CThr() noexcept(false); }; struct CCt { CCt(); ~CCt(); }; struct CNoCt { CNoCt() noexcept; }; struct CPol { virtual ~CPol(); }; struct CPd : CPol { }; struct CDa { int m_n; CDa(int = fg_I()) noexcept; }; void fg_Def(int _n = fg_I()) noexcept; extern void (*g_pf)(); extern void (*g_pfn)() noexcept; struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } }; struct CAg { int m_a = fg_I(); int m_b; }; struct CInh { CInh(int); }; struct CIn2 : CInh { using CInh::CInh; }; struct CNew { static void *operator new(decltype(sizeof(0))); int m_n; }; struct CCnv { operator int() const; }; long double operator ""_x(long double); struct CMbr { CThr m_t; };
struct CThT { CThT() noexcept; ~CThT() noexcept(false); int f_N() const noexcept; }; void fg_ByV(CThT _t) noexcept; void fg_DefT(int _n = CThT().f_N()) noexcept; struct CCp { CCp() noexcept; CCp(CCp const &); ~CCp(); int m_n; }; struct CHasCp { CCp m_a; int m_n; }; struct CEq { bool operator == (CEq const &) const; }; struct CVb { virtual void f() noexcept; void g(); }; template <bool b> void fg_Cond() noexcept(b); template <typename T> void fg_CondT(T const &_t) noexcept(noexcept(T(_t))); struct CImp { CThT m_t; }; struct CImpB : CThT { }; struct CWr { CThT m_t; ~CWr() { } }; struct CWrN { CThT m_t; ~CWrN() noexcept { } }; struct CVirD { virtual ~CVirD(); }; struct CUndf; inline void *operator new(decltype(sizeof(0)), void *p) noexcept { return p; } using FNo = void () noexcept; using FMay = void (); extern FNo &g_rNo; extern FMay &g_rMay; __attribute__((nothrow)) void fg_NoA(); extern "C" void fg_C(); void fg_Old() throw(); struct CNtAg { int m_n; CNtAg() = default; }; struct CConv { operator int () const noexcept; explicit operator bool () const; }; struct CIt { int *m_p; int &operator * () const noexcept; CIt &operator ++ () noexcept; bool operator != (CIt const &) const noexcept; }; struct CRg { CIt begin() const; CIt end() const noexcept; }; struct CRgN { CIt begin() const noexcept; CIt end() const noexcept; }; struct CRgI { struct It { int *m_p; int &operator * () const noexcept; It &operator ++ (); bool operator != (It const &) const noexcept; }; It begin() const noexcept; It end() const noexcept; }; struct CDl { void operator delete (void *) noexcept(false); int m_n; }; struct CNwN { static void *operator new (decltype(sizeof(0))) noexcept; int m_n; }; struct CNwC { CNwC(); static void *operator new (decltype(sizeof(0))) noexcept; }; struct CAgA { CAg m_a[2]; }; struct CAgO { CAg m_a; int m_n; }; int fg_IN() noexcept; struct CAgN { int m_a = fg_IN(); int m_b; }; void fg_ArgM(int, int = fg_I()) noexcept; void fg_DefD(int _n = fg_IN()) noexcept; extern int &g_rI; struct CMf { void f_No() noexcept; void f_May(); }; extern void (CMf::*g_pmNo)() noexcept; extern void (CMf::*g_pmMay)(); extern CMf g_Mf; enum class EE { a }; struct CTc { CTc(int) ; }; void fg_Tc(CTc const &) noexcept; struct COvl { void operator , (int); int operator + (int) const; COvl &operator = (int); int operator [] (int) const; COvl *operator -> (); void f() noexcept; void operator () () noexcept; }; extern COvl g_Ov;
extern bool g_b9; int *fg_New9(); namespace std { class type_info; }
void k001(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k002(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_No(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k003(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_ByV(CThT()); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a parameter whose end throws
// CHECK-MESSAGES: :[[@LINE-1]]:197: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k004(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CThT t; fg_ByV(t); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k005(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_DefT(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a default whose temporary throws as it ends
// CHECK-MESSAGES: :[[@LINE-1]]:192: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k006(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_ArgM(1); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a default after an argument
// CHECK-MESSAGES: :[[@LINE-1]]:193: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k007(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_DefD(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a noexcept default
void k008(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAg a{.m_b = 1}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k009(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAg a[2] = {}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W in an array filler
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k010(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAg a[2]{{.m_b = 1}}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W in an array, some given
// CHECK-MESSAGES: :[[@LINE-1]]:203: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k011(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAgA a{}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k012(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAgO a{{}, 1}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W nested in a list
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k013(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAgN a{.m_b = 1}; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a noexcept one
void k014(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; auto *p = new CAg{}; (void)p; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W with new
// CHECK-MESSAGES: :[[@LINE-1]]:211: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k015(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CAg a = CAg(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W value made
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k016(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)CAg{}.m_b; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k017(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int n = CCp().m_n; (void)n; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C? noexcept constructor
void k018(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a; CCp b = a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k019(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CHasCp a{}; CHasCp b = a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a copy by the compiler
// CHECK-MESSAGES: :[[@LINE-1]]:207: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k020(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a[2]; auto [x, y] = a; (void)x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an array copied
// CHECK-MESSAGES: :[[@LINE-1]]:217: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k021(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a; auto q9 = [a] { }; (void)q9; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a capture by copy
// CHECK-MESSAGES: :[[@LINE-1]]:217: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k022(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a; auto q9 = [b = a] { }; (void)q9; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:221: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k023(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a[2]; auto q9 = [a] { (void)a; }; (void)q9; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an array captured
// CHECK-MESSAGES: :[[@LINE-1]]:229: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k024(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; auto q9 = [n = fg_I()] { return n; }; (void)q9; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a call in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:229: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k025(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; auto q9 = [&] { fg_May(); }; (void)q9; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C made, not run
void k026(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; ({ fg_May(); }); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k027(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int n = ({ int k = fg_I(); k; }); (void)n; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:224: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k028(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)__builtin_choose_expr(1, fg_I(), 0); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W chosen
// CHECK-MESSAGES: :[[@LINE-1]]:224: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k029(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)_Generic(0, int: fg_I(), default: 0); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:225: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k030(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)sizeof(fg_I()); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C unevaluated
void k031(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)noexcept(fg_I()); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:205: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k032(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CEq a, b; (void)(a != b); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W rewritten
// CHECK-MESSAGES: :[[@LINE-1]]:207: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k033(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CEq a, b; (void)(a == b); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:207: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k034(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CVb v; v.f(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a virtual noexcept
void k035(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; extern CVb &g_rVb; g_rVb.f(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k036(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_Cond<true>(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k037(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_Cond<false>(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k038(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_CondT(1); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k039(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CCp a; fg_CondT(a); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:201: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k040(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CImp a{}; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a member can
// CHECK-MESSAGES: :[[@LINE-1]]:195: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k041(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CImpB a{}; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a base can
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k042(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CWr a{}; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a written one, by its member
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k043(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CWrN a{}; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C noexcept
void k044(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CImp a[2]{}; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k045(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CImp const &r = CImp(); (void)r; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // ? extended past the try
void k046(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; { CImp const &r = CImp(); (void)r; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an extended temporary ends
// CHECK-MESSAGES: :[[@LINE-1]]:218: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k047(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)CImp(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a temporary ends
// CHECK-MESSAGES: :[[@LINE-1]]:195: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k048(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_b9 ? (void)CImp() : (void)0; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:212: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k049(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_rNo(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k050(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_rMay(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k051(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_NoA(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C by the attribute
void k052(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_C(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a C function
// CHECK-MESSAGES: :[[@LINE-1]]:189: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k053(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_Old(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C throw()
void k054(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (g_Mf.*g_pmNo)(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k055(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (g_Mf.*g_pmMay)(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k056(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Mf.f_No(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k057(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CNtAg a; (void)a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k058(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int n = CConv(); (void)n; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k059(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; if (CConv()) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a conversion to bool
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k060(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; for (int x : CRg()) (void)x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W begin
// CHECK-MESSAGES: :[[@LINE-1]]:210: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k061(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; for (int x : CRgN()) (void)x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k062(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; for (int x : CRgI()) (void)x; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W its step
// CHECK-MESSAGES: :[[@LINE-1]]:211: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k063(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; delete _pV; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C a virtual destructor
void k064(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; delete _pU; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W? undefined class
// CHECK-MESSAGES: :[[@LINE-1]]:193: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k065(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; delete _pD; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W its operator
// CHECK-MESSAGES: :[[@LINE-1]]:193: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k066(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; delete [] _pT; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k067(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; _pT->~CThT(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W called
// CHECK-MESSAGES: :[[@LINE-1]]:195: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k068(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; _pV->~CVirD(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C called
void k069(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; new CNwN; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // ? new is taken to throw
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k070(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; new CNwC; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k071(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int *p = new (_pI) int(1); (void)p; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // ? placement
// CHECK-MESSAGES: :[[@LINE-1]]:217: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k072(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; throw 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k073(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)typeid(*_pV); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W? null
// CHECK-MESSAGES: :[[@LINE-1]]:201: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k074(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)dynamic_cast<CPd &>(*_pP); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:214: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k075(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; fg_Tc(1); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a conversion by a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k076(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov + 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k077(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov = 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k078(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov[1]; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k079(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov->f(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:192: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k080(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov, 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k081(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_Ov(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k082(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_V += 1; ++g_V; g_V = g_V ? 1 : 2; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k083(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; g_V = g_V / _n; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k084(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int k = static_cast<int>(1.5); (void)k; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k085(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; switch (fg_I()) { case 1: break; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:216: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k086(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; while (fg_B()) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k087(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; if (int n = fg_I(); n) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:208: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k088(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; static CCt s; (void)s; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:204: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k089(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; static int s = fg_I(); (void)s; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:213: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k090(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int a[2] = {fg_IN(), 1}; (void)a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k091(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int a[2] = {fg_I(), 1}; (void)a; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:214: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k092(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; ^{ fg_May(); }(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a block
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k093(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; __builtin_memset(&g_V, 0, 4); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k094(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int v[_n]; (void)v; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k095(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; int v[fg_I()]; (void)v; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a length
// CHECK-MESSAGES: :[[@LINE-1]]:205: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k096(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)sizeof(int[fg_I()]); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W? a length
// CHECK-MESSAGES: :[[@LINE-1]]:208: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
void k097(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; goto x; x:; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C
void k098(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; CThr t; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // ? its end is after the store
void k099(CVirD *_pV, CUndf *_pU, CDl *_pD, CThT *_pT, CPol *_pP, int *_pI, int _n) { int *l = nullptr; auto c = [&] { l = &t_V; (void)*fg_New9(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p', which {{.*}}
