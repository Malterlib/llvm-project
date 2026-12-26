// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What a keeper that is lent holds comes out by any operand that can take it (R202). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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

struct CG { CG(DMibKeepsArgument TCFunction<void ()> _f); CG(CG const &); CG(CG &&); CG &operator = (CG const &); ~CG(); TCFunction<void ()> m_f; CG f_Share() const; CG f_ShareP(DMibReturnsPart() int const &) const; void f_Look() const; void f_Into(CG &o_r) const; virtual void f_Virt() const; bool operator == (CG const &) const; void f_Add(DMibKeepsArgument TCFunction<void ()> _f); };
struct CGh { CG m_G; int m_i; }; struct CV { CV(CG const &); CG const *m_p; ~CV(); }; struct CVb { CG const *m_p; CVb(CG const &_r) : m_p(&_r) { } }; struct CVi : CV { using CV::CV; }; struct CVib : CVb { using CVb::CVb; }; struct CVd { CV m_V; CVd(CG const &_r) : m_V(_r) { } }; struct CVn { CV m_V; }; struct CVt { template <typename T> CVt(T const &); }; struct CVtb { void const *m_p; template <typename T> CVtb(T const &_r) : m_p(&_r) { } }; struct CVdel { CVdel(CG const &_r); CVdel(CG const &_r, int) : CVdel(_r) { } };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:139: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
struct CCp { CG m_G; CCp(CG const &_g) : m_G(_g) { } CCp(CCp const &) = default; }; struct CDi { CDi(CG const &); int m_x = fg_Side(); static int fg_Side(); }; struct CIn { CG m_a[2]; };
inline CG *g_pG; inline CG const *g_pcG; inline CG g_G(TCFunction<void ()>{}); inline CGh g_Gh{g_G, 0}; inline CV *g_pV; void fg_Obs(CG const &); void fg_ObsP(CG const *); CG fg_Same(CG const &); CG const &fg_Ref(CG const &); void fg_Body(CG const &_r) { g_G = _r; } void fg_BodyN(CG const &_r) { } void fg_Out(CG const &, CG &); void fg_Keep(DMibKeepsArgument CG const &); template <typename T> void fg_Tn(T const &); template <typename T> void fg_Tb(T const &_r) { g_G = _r; } extern void (*g_pf)(CG const &); void fg_Later(CG const &); struct CSink { void operator << (CG const &) const; void f_C(CG const &); virtual void f_V(CG const &); }; struct CSinkD : CSink { void f_V(CG const &_r) override { g_G = _r; } }; inline CSink g_S; void fg_Def(int, CG const & = g_G); void fg_Val(CG);
CGh fg_Wrap(CG const &); CG *fg_Clone(CG const &); TCFunction<void ()> fg_Fn(CG const &); CG fg_SameP(CG const *); int fg_Num(CG const &); CG operator + (CG const &, CG const &); struct CMk { CG f_Mk(CG const &) const; static CG fs_Mk(CG const &); virtual CG f_VMk(CG const &) const; }; inline CMk g_Mk; template <typename T> T fg_SameT(T const &); CG fg_SameD(DMibReturnsPart() CG const &); CSink &fg_Sk(); struct CSd2 { CG m_a[2]; CG *m_p; }; TCFunction<void ()> fg_FnV(TCFunction<void ()> const &);
struct CPt { CG *m_p; }; struct CPr { CG &m_r; }; struct CBx { void f_Put(CG const &); void f_PutC(CG const &) const; mutable CG m_G{TCFunction<void ()>{}}; }; struct CPimpl { void *mp_p; void f_Put(CG const &); void f_PutC(CG const &) const; }; struct CNum { int m_n; void f_Put(CG const &); }; struct CEmpty { void f_Put(CG const &); }; inline CBx g_Bx; inline CPimpl g_Pi; inline CNum g_Nu; inline CEmpty g_Em; inline TCFunction<void (CG const &)> g_Fn; struct CCall { void operator () (CG const &) const; CG *m_p; }; inline CCall g_Ca;
void fg_OutPt(CG const &, CPt); void fg_OutPr(CG const &, CPr); void fg_OutPtC(CG const &, CPt const &); void fg_OutPP(CG const &, CG *const &); void fg_OutS(CG const &, NMib::NStorage::TCSharedPointer<CG>); void fg_OutSC(CG const &, NMib::NStorage::TCSharedPointer<CG> const &); void fg_OutR(CG const &, CG &&); void fg_OutV(CG const &, void *); void fg_OutC(CG const &, CG const &); void fg_OutN(CG const &, int &); void fg_OutF(CG const &, TCFunction<void (CG const &)>); void fg_OutFR(CG const &, TCFunction<void ()> &); void fg_OutK(CG const &, DMibKeepsArgument CG &); inline NMib::NStorage::TCSharedPointer<CG> g_Sp; DMibFreshStorage CG *fg_NewC(CG const &); int fg_NumO(CG const &, CG &); struct CMut { mutable CG *m_p; void f_P(CG const &) const; }; inline CMut g_Mu; struct CTk { CTk(CG const &, CG &); }; struct CTkP { CTkP(CG const &, CPt); };
void fg_KeepB(void (^_f)());
#define F [this] { mp_M.f_Clear(); }
struct K001 : CActor { DE CMap mp_M; K001() { CG G(F); fg_OutPt(G, CPt{&g_G}); } }; // W|W by-value-pointer-holder ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K002 : CActor { DE CMap mp_M; K002() { CG G(F); fg_OutPr(G, CPr{g_G}); } }; // W|W by-value-reference-holder ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K003 : CActor { DE CMap mp_M; K003() { CG G(F); fg_OutPtC(G, CPt{&g_G}); } }; // W|W const-ref-pointer-holder ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K004 : CActor { DE CMap mp_M; K004() { CG G(F); fg_OutPP(G, g_pG); } }; // W|W const-ref-pointer ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K005 : CActor { DE CMap mp_M; K005() { CG G(F); fg_OutS(G, g_Sp); } }; // W|W shared-by-value ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K006 : CActor { DE CMap mp_M; K006() { CG G(F); fg_OutSC(G, g_Sp); } }; // W|W shared-to-const ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K007 : CActor { DE CMap mp_M; K007() { CG G(F); fg_OutR(G, static_cast<CG &&>(g_G)); } }; // W|W rvalue ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K008 : CActor { DE CMap mp_M; K008() { CG G(F); fg_OutV(G, &g_G); } }; // W|W void-pointer-other ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K009 : CActor { DE CMap mp_M; K009() { CG G(F); fg_OutC(G, g_G); } }; // C|W const-other ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K010 : CActor { DE CMap mp_M; K010() { CG G(F); fg_OutN(G, g_n); } }; // C|W number-other ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K011 : CActor { DE CMap mp_M; K011() { CG G(F); fg_OutF(G, g_Fn); } }; // W|W function-by-value ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K012 : CActor { DE CMap mp_M; K012() { CG G(F); fg_OutFR(G, g_f); } }; // W|W function-ref ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K013 : CActor { DE CMap mp_M; K013() { CG G(F); fg_OutK(G, g_G); } }; // W|W kept-other ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K014 : CActor { DE CMap mp_M; K014() { CG G(F); fg_NumO(G, g_G); } }; // W|W number-and-other ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K015 : CActor { DE CMap mp_M; K015() { CG G(F); g_Bx.f_Put(G); } }; // W|W into-the-object ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K016 : CActor { DE CMap mp_M; K016() { CG G(F); g_Bx.f_PutC(G); } }; // W|W const-mutable ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K017 : CActor { DE CMap mp_M; K017() { CG G(F); g_Pi.f_Put(G); } }; // W|W pimpl ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K018 : CActor { DE CMap mp_M; K018() { CG G(F); g_Pi.f_PutC(G); } }; // W|W pimpl-const ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K019 : CActor { DE CMap mp_M; K019() { CG G(F); g_Nu.f_Put(G); } }; // C|W numbers-only ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K020 : CActor { DE CMap mp_M; K020() { CG G(F); g_Em.f_Put(G); } }; // C|W empty ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K021 : CActor { DE CMap mp_M; K021() { CG G(F); g_Mu.f_P(G); } }; // W|W const-mutable-pointer ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K022 : CActor { DE CMap mp_M; K022() { CG G(F); g_Fn(G); } }; // W|W function-object-called ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K023 : CActor { DE CMap mp_M; K023() { CG G(F); g_Ca(G); } }; // W|W callable-const ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K024 : CActor { DE CMap mp_M; K024() { CG G(F); g_pG = fg_NewC(G); } }; // W|W fresh-storage-copy ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K025 : CActor { DE CMap mp_M; K025() { CG G(F); CTk t(G, g_G); } }; // W|W ctor-other ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K026 : CActor { DE CMap mp_M; K026() { CG G(F); CTkP t(G, CPt{&g_G}); } }; // W|W ctor-by-value-holder ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K027 : CActor { DE CMap mp_M; K027() { CG G(F); fg_KeepB(^{ fg_Obs(G); }); } }; // W|W block-copy ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K028 : CActor { DE CMap mp_M; K028() { CG G(F); auto &r = G; fg_KeepB(^{ fg_Obs(r); }); } }; // W|W block-reference ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:78: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K029 : CActor { DE CMap mp_M; K029() { CG G(F); CG *q = &G; fg_KeepB(^{ fg_ObsP(q); }); } }; // W|W block-pointer ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:77: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K030 : CActor { DE CMap mp_M; K030() { CG G(F); auto l = [&] { fg_KeepB(^{ fg_Obs(G); }); }; l(); } }; // W|W block-in-closure ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:80: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K031 : CActor { DE CMap mp_M; K031() { CG G(F); CPt L{nullptr}; CG H(TCFunction<void ()>{}); L.m_p = &H; fg_OutPt(G, L); } }; // W|W known (right: C|W) by-value-local-holder ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K032 : CActor { DE CMap mp_M; K032() { CG G(F); CG H(TCFunction<void ()>{}); fg_Out(G, H); } }; // W|W known (right: C|W) local-other ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K033 : CActor { DE CMap mp_M; K033() { CG G(F); CG H(TCFunction<void ()>{}); fg_Out(G, H); g_G = H; } }; // W|W local-other-leaves ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K034 : CActor { DE CMap mp_M; K034() { CG G(F); CBx B; B.f_Put(G); } }; // C|W local-object ctor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K035 : CActor { DE CMap mp_M; K035() { CG G(F); auto b = fg_Same(G); g_G = b; } }; // W|W kept-then-out ctor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K036 : CActor { DE CMap mp_M; K036() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPt(G, CPt{&g_G}); } }; // W|W by-value-pointer-holder add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K037 : CActor { DE CMap mp_M; K037() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPr(G, CPr{g_G}); } }; // W|W by-value-reference-holder add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K038 : CActor { DE CMap mp_M; K038() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPtC(G, CPt{&g_G}); } }; // W|W const-ref-pointer-holder add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K039 : CActor { DE CMap mp_M; K039() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPP(G, g_pG); } }; // W|W const-ref-pointer add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K040 : CActor { DE CMap mp_M; K040() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutS(G, g_Sp); } }; // W|W shared-by-value add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K041 : CActor { DE CMap mp_M; K041() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutSC(G, g_Sp); } }; // W|W shared-to-const add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K042 : CActor { DE CMap mp_M; K042() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutR(G, static_cast<CG &&>(g_G)); } }; // W|W rvalue add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K043 : CActor { DE CMap mp_M; K043() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutV(G, &g_G); } }; // W|W void-pointer-other add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K044 : CActor { DE CMap mp_M; K044() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutC(G, g_G); } }; // W|W const-other add (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K045 : CActor { DE CMap mp_M; K045() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutN(G, g_n); } }; // W|W number-other add (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K046 : CActor { DE CMap mp_M; K046() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutF(G, g_Fn); } }; // W|W function-by-value add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K047 : CActor { DE CMap mp_M; K047() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutFR(G, g_f); } }; // W|W function-ref add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K048 : CActor { DE CMap mp_M; K048() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutK(G, g_G); } }; // W|W kept-other add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K049 : CActor { DE CMap mp_M; K049() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_NumO(G, g_G); } }; // W|W number-and-other add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K050 : CActor { DE CMap mp_M; K050() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Bx.f_Put(G); } }; // W|W into-the-object add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K051 : CActor { DE CMap mp_M; K051() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Bx.f_PutC(G); } }; // W|W const-mutable add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K052 : CActor { DE CMap mp_M; K052() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pi.f_Put(G); } }; // W|W pimpl add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K053 : CActor { DE CMap mp_M; K053() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pi.f_PutC(G); } }; // W|W pimpl-const add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K054 : CActor { DE CMap mp_M; K054() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Nu.f_Put(G); } }; // W|W numbers-only add (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K055 : CActor { DE CMap mp_M; K055() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Em.f_Put(G); } }; // W|W empty add (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K056 : CActor { DE CMap mp_M; K056() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Mu.f_P(G); } }; // W|W const-mutable-pointer add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K057 : CActor { DE CMap mp_M; K057() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Fn(G); } }; // W|W function-object-called add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K058 : CActor { DE CMap mp_M; K058() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Ca(G); } }; // W|W callable-const add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K059 : CActor { DE CMap mp_M; K059() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_pG = fg_NewC(G); } }; // W|W fresh-storage-copy add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K060 : CActor { DE CMap mp_M; K060() { CG G(TCFunction<void ()>{}); G.f_Add(F); CTk t(G, g_G); } }; // W|W ctor-other add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K061 : CActor { DE CMap mp_M; K061() { CG G(TCFunction<void ()>{}); G.f_Add(F); CTkP t(G, CPt{&g_G}); } }; // W|W ctor-by-value-holder add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K062 : CActor { DE CMap mp_M; K062() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_KeepB(^{ fg_Obs(G); }); } }; // W|W block-copy add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K063 : CActor { DE CMap mp_M; K063() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto &r = G; fg_KeepB(^{ fg_Obs(r); }); } }; // W|W block-reference add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:110: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K064 : CActor { DE CMap mp_M; K064() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG *q = &G; fg_KeepB(^{ fg_ObsP(q); }); } }; // W|W block-pointer add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:109: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K065 : CActor { DE CMap mp_M; K065() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [&] { fg_KeepB(^{ fg_Obs(G); }); }; l(); } }; // W|W block-in-closure add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:112: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct K066 : CActor { DE CMap mp_M; K066() { CG G(TCFunction<void ()>{}); G.f_Add(F); CPt L{nullptr}; CG H(TCFunction<void ()>{}); L.m_p = &H; fg_OutPt(G, L); } }; // W|W known (right: C|W) by-value-local-holder add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K067 : CActor { DE CMap mp_M; K067() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG H(TCFunction<void ()>{}); fg_Out(G, H); } }; // W|W known (right: C|W) local-other add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K068 : CActor { DE CMap mp_M; K068() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG H(TCFunction<void ()>{}); fg_Out(G, H); g_G = H; } }; // W|W local-other-leaves add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K069 : CActor { DE CMap mp_M; K069() { CG G(TCFunction<void ()>{}); G.f_Add(F); CBx B; B.f_Put(G); } }; // W|W local-object add (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct K070 : CActor { DE CMap mp_M; K070() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto b = fg_Same(G); g_G = b; } }; // W|W kept-then-out add
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
