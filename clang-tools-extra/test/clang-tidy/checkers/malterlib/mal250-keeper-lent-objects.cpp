// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What an object can take of a lent keeper through a const member function (R202 (b)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
template <typename D> struct TCrtp { void f_Put(CG const &) const; void f_PutN(CG const &); }; struct CDc : TCrtp<CDc> { CG m_g{TCFunction<void ()>{}}; }; inline CDc g_Dc;
struct CEmB { void f_Put(CG const &); }; struct CDe : CEmB { CG *m_p; }; inline CDe g_De; struct CEm2 { void f_Put(CG const &); }; inline CEm2 g_Em2;
struct CVcp { void const *m_p; void f_P(CG const &) const; }; inline CVcp g_Vcp; struct CNm { int m_n; void f_P(CG const &) const; void f_NC(CG const &); }; inline CNm g_Nm; struct CNmu { mutable int m_n; void f_P(CG const &) const; }; inline CNmu g_Nmu;
struct CFnm { TCFunction<void (CG const &)> m_f; void f_P(CG const &) const; }; inline CFnm g_Fnm; struct CFnn { TCFunction<void (int)> m_f; void f_P(CG const &) const; }; inline CFnn g_Fnn; struct CPcm { CG const *m_p; void f_P(CG const &) const; }; inline CPcm g_Pcm; struct CPcn { CNm const *m_p; int *m_pI; void f_P(CG const &) const; }; inline CPcn g_Pcn; struct CPf { void (*m_pf)(CG const &); void f_P(CG const &) const; }; inline CPf g_Pf; struct CPv { void (*m_pf)(void const *); void f_P(CG const &) const; }; inline CPv g_Pv; struct CPmf { void (CG::*m_pm)(CG const &); void f_P(CG const &) const; }; inline CPmf g_Pmf;
struct CShm { NMib::NStorage::TCSharedPointer<CG> m_p; void f_P(CG const &) const; }; inline CShm g_Shm; struct CShc { NMib::NStorage::TCSharedPointer<CG const> m_p; void f_P(CG const &) const; }; inline CShc g_Shc; struct CShi { NMib::NStorage::TCSharedPointer<int> m_p; void f_P(CG const &) const; }; inline CShi g_Shi; struct CUnd9; struct CUdm { CUnd9 *m_p; void f_P(CG const &) const; }; inline CUdm g_Udm; struct CSelfN { CSelfN *m_p; int m_n; void f_P(CG const &) const; }; inline CSelfN g_SelfN; struct CSelfM { CSelfM const *m_p; mutable CG *m_g; void f_P(CG const &) const; }; inline CSelfM g_SelfM; struct CArrm { CG *m_a[2]; void f_P(CG const &) const; }; inline CArrm g_Arrm; struct CUn9 { union { CG *m_p; int m_n; }; void f_P(CG const &) const; }; inline CUn9 g_Un9; struct CStrm { CStr m_s; int m_a[4]; void f_P(CG const &) const; }; inline CStrm g_Strm; struct CVif { virtual void f_P(CG const &) const; }; struct CViD : CVif { CG *m_g; }; inline CVif &g_Vi = *new CViD; struct CRefm { CG &m_r; void f_P(CG const &) const; }; extern CRefm g_Refm;
struct CKeyv { static CKeyv s_G; void f_P(CG const &) const; }; void fg_Out1(CG const &, void const *); void fg_Out2(CG const &, CPcm); void fg_Out3(CG const &, CNm const &); void fg_Out4(CG const &, CStr const &); void fg_Out5(CG const &, __UINTPTR_TYPE__); void fg_Out6(CG const &, TCFunction<void (int)> const &); void fg_Out7(CG const &, TCFunction<void ()> const &); void fg_Out8(CG const &, void (*)(CG const &)); void fg_Out9(CG const &, void (*)(int)); void fg_Out10(CG const &, CFnm const &); void fg_Out11(CG const &, CVif const &); void fg_Out12(CG const &, char const *); void fg_Out13(CG const &, CShm const &); void fg_Out14(CG const &, NMib::NStorage::TCSharedPointer<CG const>); void fg_Out15(CG const &, CG const *const *); void fg_Out16(CG const &, CG **); void fg_Out17(CG const &, CG *&&); void fg_Out18(CG const &, int (&)[2]); void fg_Out19(CG const &, TCFunction<void (CG const &)> const & = TCFunction<void (CG const &)>()); void fg_Out20(CG const &, TCFunction<void (CG const &)>); void fg_Out21(CG const &, CPf const &); void fg_Out22(CG const &, CSelfN const &); extern CG const *const *g_ppc; template <typename T> CG const &fg_Fr(T const &); DMibFreshStorage CG const *fg_NewCC(CG const &); DMibFreshStorage int *fg_NewI(CG const &); struct COp { CG *m_p; bool operator == (CG const &) const; void operator [] (CG const &) const; operator bool () const; }; inline COp g_Op; bool operator < (CG const &, CG const &); bool operator < (CG const &, CPt const &);
void fg_Cmp(CG const &, CG const &); extern CStr g_Str;
extern int *g_pI9;
struct N001 : CActor { DE CMap mp_M; N001() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Dc.f_Put(G); } }; // W|W const, and only a value in the object: it takes a cast (R202 (b)) (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N002 : CActor { DE CMap mp_M; N002() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Dc.f_PutN(G); } }; // W|W an empty base, not const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N003 : CActor { DE CMap mp_M; N003() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_De.f_Put(G); } }; // W|W an empty base of what has a pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N004 : CActor { DE CMap mp_M; N004() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Em2.f_Put(G); } }; // W|W empty (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N005 : CActor { DE CMap mp_M; N005() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Vcp.f_P(G); } }; // ? void const pointer (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N006 : CActor { DE CMap mp_M; N006() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Nm.f_P(G); } }; // W|W numbers (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N007 : CActor { DE CMap mp_M; N007() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Nm.f_NC(G); } }; // W|W numbers, not const (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N008 : CActor { DE CMap mp_M; N008() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Nmu.f_P(G); } }; // W|W mutable number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N009 : CActor { DE CMap mp_M; N009() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Fnm.f_P(G); } }; // W|W a function object with it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N010 : CActor { DE CMap mp_M; N010() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Fnn.f_P(G); } }; // W|W a function object of a number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N011 : CActor { DE CMap mp_M; N011() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pcm.f_P(G); } }; // ? pointer to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N012 : CActor { DE CMap mp_M; N012() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pcn.f_P(G); } }; // W|W pointers to numbers (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N013 : CActor { DE CMap mp_M; N013() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pf.f_P(G); } }; // W|W function pointer member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N014 : CActor { DE CMap mp_M; N014() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pv.f_P(G); } }; // W|W function pointer of void
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N015 : CActor { DE CMap mp_M; N015() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Pmf.f_P(G); } }; // W|W member function pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N016 : CActor { DE CMap mp_M; N016() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Shm.f_P(G); } }; // W|W shared member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N017 : CActor { DE CMap mp_M; N017() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Shc.f_P(G); } }; // ? shared to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N018 : CActor { DE CMap mp_M; N018() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Shi.f_P(G); } }; // W|W shared number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N019 : CActor { DE CMap mp_M; N019() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Udm.f_P(G); } }; // W|W pimpl
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N020 : CActor { DE CMap mp_M; N020() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_SelfN.f_P(G); } }; // W|W known (right: C|W) a list of numbers
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N021 : CActor { DE CMap mp_M; N021() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_SelfM.f_P(G); } }; // W|W mutable pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N022 : CActor { DE CMap mp_M; N022() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Arrm.f_P(G); } }; // W|W array of pointers
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N023 : CActor { DE CMap mp_M; N023() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Un9.f_P(G); } }; // W|W a union
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N024 : CActor { DE CMap mp_M; N024() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Strm.f_P(G); } }; // W|W a string (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N025 : CActor { DE CMap mp_M; N025() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Vi.f_P(G); } }; // W|W an interface
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N026 : CActor { DE CMap mp_M; N026() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Refm.f_P(G); } }; // W|W a reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N027 : CActor { DE CMap mp_M; N027() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out1(G, &g_G); } }; // ? void const (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N028 : CActor { DE CMap mp_M; N028() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out2(G, g_Pcm); } }; // ? by value, pointer to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N029 : CActor { DE CMap mp_M; N029() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out3(G, g_Nm); } }; // W|W known (right: C|W) number object
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N030 : CActor { DE CMap mp_M; N030() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out4(G, g_Str); } }; // W|W string (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N031 : CActor { DE CMap mp_M; N031() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out5(G, (__UINTPTR_TYPE__)&g_G); } }; // ? number of an address (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N032 : CActor { DE CMap mp_M; N032() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out6(G, g_Fnn.m_f); } }; // W|W known (right: C|W) function of a number
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N033 : CActor { DE CMap mp_M; N033() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out7(G, G.m_f); } }; // ? function of nothing
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N034 : CActor { DE CMap mp_M; N034() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out8(G, &fg_Obs); } }; // W|W function pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N035 : CActor { DE CMap mp_M; N035() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out9(G, nullptr); } }; // W|W function of a number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N036 : CActor { DE CMap mp_M; N036() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out10(G, g_Fnm); } }; // W|W holds a function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N037 : CActor { DE CMap mp_M; N037() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out11(G, g_Vi); } }; // W|W an interface to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N038 : CActor { DE CMap mp_M; N038() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out12(G, "a"); } }; // W|W text (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N039 : CActor { DE CMap mp_M; N039() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out13(G, g_Shm); } }; // W|W holds a shared owner
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N040 : CActor { DE CMap mp_M; N040() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out14(G, nullptr); } }; // ? shared to const, null
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N041 : CActor { DE CMap mp_M; N041() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out15(G, g_ppc); } }; // W|W known (right: C|W) pointers to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N042 : CActor { DE CMap mp_M; N042() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out16(G, &g_pG); } }; // W|W pointer to pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N043 : CActor { DE CMap mp_M; N043() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out17(G, &g_G); } }; // W|W a pointer by rvalue
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N044 : CActor { DE CMap mp_M; N044() { CG G(TCFunction<void ()>{}); G.f_Add(F); int a[2]; fg_Out18(G, a); } }; // W|W an array of numbers (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N045 : CActor { DE CMap mp_M; N045() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out19(G); } }; // W|W known (right: C|W) default empty function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N046 : CActor { DE CMap mp_M; N046() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out19(G, {}); } }; // W|W empty function (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N047 : CActor { DE CMap mp_M; N047() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out19(G, nullptr); } }; // ? null function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N048 : CActor { DE CMap mp_M; N048() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out20(G, TCFunction<void (CG const &)>()); } }; // W|W empty by value (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N049 : CActor { DE CMap mp_M; N049() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out21(G, g_Pf); } }; // W|W holds a function pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N050 : CActor { DE CMap mp_M; N050() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Out22(G, g_SelfN); } }; // W|W known (right: C|W) a list of numbers
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N051 : CActor { DE CMap mp_M; N051() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_pcG = fg_NewCC(G); } }; // W|W fresh, to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N052 : CActor { DE CMap mp_M; N052() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_pI9 = fg_NewI(G); } }; // W|W fresh number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N053 : CActor { DE CMap mp_M; N053() { CG G(TCFunction<void ()>{}); G.f_Add(F); (void)(g_Op == G); } }; // ? operator of an object with a pointer (reported as on the pushed head: R249)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N054 : CActor { DE CMap mp_M; N054() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Op[G]; } }; // W|W the same
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N055 : CActor { DE CMap mp_M; N055() { CG G(TCFunction<void ()>{}); G.f_Add(F); (void)(G < G); } }; // C compared (reported as on the pushed head: R249)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N056 : CActor { DE CMap mp_M; N056() { CG G(TCFunction<void ()>{}); G.f_Add(F); CPt q{&g_G}; (void)(G < q); } }; // C compared with a holder (reported as on the pushed head: R249)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N057 : CActor { DE CMap mp_M; N057() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Cmp(G, G); } }; // W|W twice (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N058 : CActor { DE CMap mp_M; N058() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG H(TCFunction<void ()>{}); fg_Cmp(G, H); } }; // W|W two keepers (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N059 : CActor { DE CMap mp_M; N059() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Obs(static_cast<CG const &>(G)); } }; // W|W cast (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N060 : CActor { DE CMap mp_M; N060() { CG G(TCFunction<void ()>{}); G.f_Add(F); CPt L{nullptr}; CG H(TCFunction<void ()>{}); L.m_p = &H; fg_OutPt(G, L); } }; // W|W known (right: C|W) local holder of a local
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N061 : CActor { DE CMap mp_M; N061() { CG G(TCFunction<void ()>{}); G.f_Add(F); CPt L{nullptr}; fg_OutPt(G, L); } }; // W|W known (right: C|W) local holder of null
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N062 : CActor { DE CMap mp_M; N062() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPt(G, CPt{nullptr}); } }; // W|W known (right: C|W) temporary holder of null
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N063 : CActor { DE CMap mp_M; N063() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_OutPt(G, CPt{}); } }; // W|W known (right: C|W) temporary, empty
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N064 : CActor { DE CMap mp_M; N064() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG H(TCFunction<void ()>{}); fg_OutPt(G, CPt{&H}); } }; // W|W known (right: C|W) temporary holder of a local
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N065 : CActor { DE CMap mp_M; N065() { CG G(TCFunction<void ()>{}); G.f_Add(F); CG H(TCFunction<void ()>{}); fg_OutPt(G, CPt{&H}); g_G = H; } }; // W|W and out
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N066 : CActor { DE CMap mp_M; N066() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [&] { auto m = [&] { fg_KeepB(^{ fg_Obs(G); }); }; m(); }; l(); } }; // W|W block in two closures
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:127: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct N067 : CActor { DE CMap mp_M; N067() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [G] { fg_KeepB(^{ fg_Obs(G); }); }; l(); } }; // W|W block in a closure with a copy
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N068 : CActor { DE CMap mp_M; N068() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [g = &G] { fg_KeepB(^{ fg_Obs(*g); }); }; l(); } }; // W|W block in a closure with a pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:117: warning: 'G' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
struct N069 : CActor { DE CMap mp_M; N069() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_KeepB(^{ auto l = [&] { fg_Obs(G); }; l(); }); } }; // ? closure in a block
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N070 : CActor { DE CMap mp_M; N070() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [&] { CG H(G); fg_KeepB(^{ fg_Obs(H); }); }; l(); } }; // W|W a copy in a block
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
