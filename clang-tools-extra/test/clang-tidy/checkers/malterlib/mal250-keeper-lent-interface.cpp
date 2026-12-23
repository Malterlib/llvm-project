// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What implements an interface isn't told, and an empty base is asked as the class of the object: either can take what a lent keeper holds. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
struct CIp { virtual void f_P(CG const &) const = 0; virtual void f_N(CG const &) = 0; virtual ~CIp(); void f_Q(CG const &) const; }; extern CIp &g_Ip; extern CIp *g_pIp; struct CIf final : CIp { void f_P(CG const &) const override; void f_N(CG const &) override; int m_n; }; extern CIf g_If; struct CLogI : CIp { int m_n; }; extern CLogI &g_LogI; extern NMib::NStorage::TCSharedPointer<CIp> g_Sip; void fg_Ip(CG const &, CIp &); void fg_IpC(CG const &, CIp const &); struct CHip { CIp *m_p; void f_P(CG const &) const; }; extern CHip g_Hip; template <typename D> struct TCrt2 { D &f_D() { return static_cast<D &>(*this); } void f_Put(CG const &); void f_PutC(CG const &) const; }; struct CDr2 : TCrt2<CDr2> { CG *m_p; }; extern CDr2 g_Dr2; extern TCrt2<CDr2> &g_Rb;
struct N001 : CActor { DE CMap mp_M; N001() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Ip.f_P(G); } }; // W|W an interface, const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N002 : CActor { DE CMap mp_M; N002() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Ip.f_N(G); } }; // W|W an interface
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N003 : CActor { DE CMap mp_M; N003() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_pIp->f_P(G); } }; // W|W by a pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N004 : CActor { DE CMap mp_M; N004() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Sip->f_P(G); } }; // W|W by an owner
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N005 : CActor { DE CMap mp_M; N005() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Ip.f_Q(G); } }; // W|W a plain const function of an interface
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N006 : CActor { DE CMap mp_M; N006() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_If.f_P(G); } }; // W|W a final class with a number (reported as on the pushed head: R249)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N007 : CActor { DE CMap mp_M; N007() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_LogI.f_P(G); } }; // W|W an open class with a number
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N008 : CActor { DE CMap mp_M; N008() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_Ip(G, g_Ip); } }; // W|W given
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N009 : CActor { DE CMap mp_M; N009() { CG G(TCFunction<void ()>{}); G.f_Add(F); fg_IpC(G, g_Ip); } }; // W|W given to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N010 : CActor { DE CMap mp_M; N010() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Hip.f_P(G); } }; // W|W a pointer to one
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N011 : CActor { DE CMap mp_M; N011() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Dr2.f_Put(G); } }; // W|W a CRTP base
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N012 : CActor { DE CMap mp_M; N012() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Dr2.f_PutC(G); } }; // W|W a CRTP base, const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N013 : CActor { DE CMap mp_M; N013() { CG G(TCFunction<void ()>{}); G.f_Add(F); g_Rb.f_Put(G); } }; // W|W a reference to a CRTP base
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N014 : CActor { DE CMap mp_M; N014() { CG G(TCFunction<void ()>{}); G.f_Add(F); static_cast<TCrt2<CDr2> &>(g_Dr2).f_Put(G); } }; // W|W a cast to it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct N015 : CActor { DE CMap mp_M; N015() { CG G(TCFunction<void ()>{}); G.f_Add(F); auto l = [&] { g_Ip.f_P(G); }; l(); } }; // W|W in a closure
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M001 : CActor { DE CMap mp_M; M001() { CG G(F); g_Ip.f_P(G); } }; // W|W an interface, const (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M002 : CActor { DE CMap mp_M; M002() { CG G(F); g_Ip.f_N(G); } }; // W|W an interface (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M003 : CActor { DE CMap mp_M; M003() { CG G(F); g_pIp->f_P(G); } }; // W|W by a pointer (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M004 : CActor { DE CMap mp_M; M004() { CG G(F); g_Sip->f_P(G); } }; // W|W by an owner (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M005 : CActor { DE CMap mp_M; M005() { CG G(F); g_Ip.f_Q(G); } }; // W|W a plain const function of an interface (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M006 : CActor { DE CMap mp_M; M006() { CG G(F); g_If.f_P(G); } }; // C|W a final class with a number (one call)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M007 : CActor { DE CMap mp_M; M007() { CG G(F); g_LogI.f_P(G); } }; // W|W an open class with a number (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M008 : CActor { DE CMap mp_M; M008() { CG G(F); fg_Ip(G, g_Ip); } }; // W|W given (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M009 : CActor { DE CMap mp_M; M009() { CG G(F); fg_IpC(G, g_Ip); } }; // W|W given to const (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M010 : CActor { DE CMap mp_M; M010() { CG G(F); g_Hip.f_P(G); } }; // W|W a pointer to one (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M011 : CActor { DE CMap mp_M; M011() { CG G(F); g_Dr2.f_Put(G); } }; // W|W a CRTP base (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M012 : CActor { DE CMap mp_M; M012() { CG G(F); g_Dr2.f_PutC(G); } }; // W|W a CRTP base, const (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M013 : CActor { DE CMap mp_M; M013() { CG G(F); g_Rb.f_Put(G); } }; // W|W a reference to a CRTP base (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M014 : CActor { DE CMap mp_M; M014() { CG G(F); static_cast<TCrt2<CDr2> &>(g_Dr2).f_Put(G); } }; // W|W a cast to it (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct M015 : CActor { DE CMap mp_M; M015() { CG G(F); auto l = [&] { g_Ip.f_P(G); }; l(); } }; // W|W in a closure (one call)
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
