// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// In which order a use and a change of a phase function's pointer parameter run, in every kind of expression and loop, also in closures
// called where they are written (R178). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; CState *m_pRaw; };
CState *fg_State();
void fg_Re(CState *&_p);
void fg_Look(CState *const &_p);
CState *const *fg_Same(CState *const *_pp);
struct CKeep { CState *const *m_p; CKeep(CState *const *_p); void f_Set(CState *const *_p); };
struct CKeepRef { CState *const &m_r; CKeepRef(CState *const &_r); };
struct CNumber { int m_n; CNumber(CState *const &_r); };
CKeep fg_Made(CState *const *_p);
void fg_Fill(CKeep &o_k, CState *const *_p);
void fg_LookP(CState *const *_p);
int fg_Count(CState *const &_p);
struct CLeads { CKeep *m_pTo; void f_SetConst(CState *const *_p) const; };
struct CBytes { alignas(8) char m_b[8]; CBytes(CState *const *_p); CState *const *f_Get(); };
struct CMutable { mutable CKeep m_Keep{nullptr}; };
void fg_ToConst(CKeep *const &_p, CState *const *_pp);
void fg_ToConst2(CKeep *const *_p, CState *const *_pp);
void fg_ToConst3(CLeads const &_l, CState *const *_pp);
void fg_ByValue(CLeads _l, CState *const *_pp);
void fg_ToMutable(CMutable const &_m, CState *const *_pp);
void fg_ToVoid(void *_o, CState *const *_pp);
void fg_ToNumber(unsigned long &o_n, CState *const *_pp);
unsigned long fg_AsNumber(CState *const *_pp);
void fg_ToBytes(char (&o_b)[8], CState *const *_pp);
void fg_LookAt(CState *const &_p, char const *_pText, int _n, bool *o_b);
void fg_LookVoid(void const *_p);
template <int t_Depth> struct CDeep { CDeep<t_Depth - 1> m_a; CDeep<t_Depth - 1> m_b; };
template <> struct CDeep<0> { char m_n; };
extern bool g_b;
extern void const *g_pv;
int fg_Two(int, int);
void fg_May();
#define PH DMibActorPhase(Destroy) void
#define L auto l = [&](CMap &m) { m.f_Clear(); return 1; }
struct CTag { int m_n; }; bool operator == (CState *&_p, CTag); struct CEq { CState *const &m_r; }; 
struct CTg2 { }; CEq operator == (CState *const &_p, CTg2); struct CEqP { CState *const *m_pp = nullptr; bool operator == (CState *const &_p); bool operator < (CState *const *_p) const; }; bool operator < (CState *const &_p, CKeep &_k); CEq operator <=> (CState *const &_p, CTg2); bool operator != (CState *const &_p, CTg2) noexcept; bool operator > (CState *const &_p, DMibKeepsArgument CKeepRef const &_k);
void fg_ToInts(int *_p, CState *const *_pp); void fg_ToInt2(int (&o_a)[4], CState *const *_pp); void fg_ToInt(int &o_n, CState *const *_pp); void fg_ToShort(short *_p, CState *const *_pp); void fg_ToLong(long *_p, CState *const *_pp); struct CPoly { virtual ~CPoly(); }; struct CStateP; void fg_Give(TCFunction<void ()> _f); template <typename F> void fg_Keep(F &&_f); template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f); struct CHF { void (*m_pf)(CState *const *); }; void fg_CbF(void (*_pf)(CState *const *), CState *const *_p); void *operator new(__SIZE_TYPE__, void *_p) noexcept; CPoly &fg_Poly(CState *&_p); namespace std { class type_info { public: bool operator == (type_info const &) const; char const *name() const; }; } using PSh = TCSharedPointer<CState>; extern PSh g_pSh;
struct CSub { int operator [] (int, int); int operator [] (int); };  CSub fg_Sub(int); extern CSub g_Sub;
int fg_One(int); int fg_Three(int, int, int); int *fg_Arr(); extern int g_a[8]; extern int g_n; using FF = int (*)(int); extern FF g_pf; FF fg_PickF(int);
struct CTwo { int m_a, m_b; }; struct CCtor { CCtor(int, int); CCtor(int); int f_M(int); int f_N(int) const; int operator () (int); int operator [] (int); CCtor &operator = (int); int m_d; };
CCtor fg_Obj(int); CCtor operator << (CCtor const &, int); CCtor operator + (CCtor const &, CCtor const &); CCtor operator , (CCtor const &, CCtor const &); bool operator && (CCtor const &, CCtor const &);
CTwo fg_Take(CTwo); struct CRes { int m_n; ~CRes(); }; int fg_R(CRes const &); int fg_Var(...); 
#define U l(_p->m_Items)
#define K [&] { _p = fg_State(); return 1; }()
void fg_I2(int &, int &, CState *const *); void fg_Lo(unsigned &, CState *const *); void fg_Hi(unsigned &, CState *const *); void fg_IP(CState *const &, int *); void fg_IP2(CState *const *, int *); void fg_Fl(float *, CState *const *); void fg_LongR(long &, CState *const *); void fg_IC(int const *, CState *const *);
struct CApp : CPhaseActor
{
	PH a01(CState *_p) { L; fg_Two(U, K); } // W arguments either way
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a02(CState *_p) { L; fg_Two(K, U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a03(CState *_p) { L; fg_Three(U, 1, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a04(CState *_p) { L; (void)(U + K); } // W +
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a05(CState *_p) { L; (void)(K * U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a06(CState *_p) { L; (void)(U < K); } // W comparison
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a07(CState *_p) { L; (void)(U | K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a08(CState *_p) { L; g_a[U] = K; } // W right first
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a09(CState *_p) { L; g_a[(K)] = U; } // C right first: the use is first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a10(CState *_p) { L; g_a[U] += K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a11(CState *_p) { L; g_a[(K)] += U; } // W false: the lowering has the left side first (R199)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a12(CState *_p) { L; (void)(U << K); } // C left first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a13(CState *_p) { L; (void)(K << U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a14(CState *_p) { L; (void)(U >> K); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a15(CState *_p) { L; (void)(U, K); } // C comma (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a16(CState *_p) { L; (void)(K, U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a17(CState *_p) { L; (void)(U && K); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a18(CState *_p) { L; (void)(K && U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a19(CState *_p) { L; (void)(U || K); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a20(CState *_p) { L; (void)(g_b ? U : K); } // C one of them (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a21(CState *_p) { L; (void)(U ? K : 0); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a22(CState *_p) { L; (void)(K ? U : 0); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a23(CState *_p) { L; (void)(fg_Arr() + U)[(K)]; } // C array first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a24(CState *_p) { L; (void)(fg_Arr() + K)[U]; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a25(CState *_p) { L; (void)U[fg_Arr() + K]; } // C written first is first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a26(CState *_p) { L; (void)K[fg_Arr() + U]; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a27(CState *_p) { L; fg_PickF(U)(K); } // C callee first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a28(CState *_p) { L; fg_PickF(K)(U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a29(CState *_p) { L; fg_Obj(U).f_M(K); } // C object first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a30(CState *_p) { L; fg_Obj(K).f_M(U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a31(CState *_p) { L; fg_Obj(U)(K); } // C operator () (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a32(CState *_p) { L; fg_Obj(K)(U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a33(CState *_p) { L; fg_Obj(U)[(K)]; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a34(CState *_p) { L; fg_Obj(K)[U]; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a35(CState *_p) { L; (void)(fg_Obj(U) << K); } // C overloaded << (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a36(CState *_p) { L; (void)(fg_Obj(K) << U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a37(CState *_p) { L; (void)(fg_Obj(U) + fg_Obj(K)); } // W overloaded +
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a38(CState *_p) { L; (void)(fg_Obj(K) + fg_Obj(U)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a39(CState *_p) { L; fg_Obj(U) = K; } // W overloaded = : right first
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a40(CState *_p) { L; fg_Obj(K) = U; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a41(CState *_p) { L; (void)(fg_Obj(U), fg_Obj(K)); } // C overloaded , (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a42(CState *_p) { L; (void)(fg_Obj(K), fg_Obj(U)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a43(CState *_p) { L; (void)(fg_Obj(K) && fg_Obj(U)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a44(CState *_p) { L; CTwo t{U, K}; (void)t; } // C list left to right (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a45(CState *_p) { L; CTwo t{K, U}; (void)t; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a46(CState *_p) { L; CCtor t{U, K}; } // C constructor in braces (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a47(CState *_p) { L; CCtor t{K, U}; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a48(CState *_p) { L; CCtor t(U, K); } // W in parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a49(CState *_p) { L; CCtor t(K, U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a50(CState *_p) { L; CTwo t(U, K); (void)t; } // C an aggregate in parentheses is left to right (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a51(CState *_p) { L; CTwo t(K, U); (void)t; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a52(CState *_p) { L; int a[2] = {U, K}; (void)a; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a53(CState *_p) { L; int a[2] = {K, U}; (void)a; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a54(CState *_p) { L; CTwo t{.m_a = U, .m_b = K}; (void)t; } // W false: designated braces
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a55(CState *_p) { L; new CCtor(U, K); } // W new
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a56(CState *_p) { L; new int[2]{K, U}; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a57(CState *_p) { L; new int[2]{U, K}; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a58(CState *_p) { L; (void)(fg_Obj(U).*(K, &CCtor::m_d)); } // C .* (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a59(CState *_p) { L; (void)(fg_Obj(K).*(U, &CCtor::m_d)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a60(CState *_p) { L; fg_Two(U, fg_One(K)); } // W deeper
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a61(CState *_p) { L; fg_Two(fg_One(U), fg_One(K) + 1); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a62(CState *_p) { L; fg_Take({U, K}); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a63(CState *_p) { L; fg_Take({K, U}); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a64(CState *_p) { L; int n = U, m = K; (void)n; (void)m; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a65(CState *_p) { L; int n = K, m = U; (void)n; (void)m; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a66(CState *_p) { L; fg_Var(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a67(CState *_p) { L; fg_Two(g_b ? U : 0, K); } // W a branch in an operand
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a68(CState *_p) { L; fg_Two(U, g_b ? K : 0); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a69(CState *_p) { L; fg_Two(g_b && U, g_b || K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a70(CState *_p) { L; g_a[g_b ? U : 0] = K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a71(CState *_p) { L; g_a[U] = g_b ? K : 0; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a72(CState *_p) { L; g_a[g_a[U]] = K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a73(CState *_p) { L; g_a[U] = g_n = K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a74(CState *_p) { L; (void)(g_n + U - (g_n = K)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a75(CState *_p) { L; g_n = U; g_n += K; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a76(CState *_p) { L; if (U) K; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH a77(CState *_p) { L; if (K) U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a78(CState *_p) { L; switch (K) { default: U; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a79(CState *_p) { L; return (void)fg_Two(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a80(CState *_p) { L; [](int, int) { }(U, K); } // W arguments of a closure called at once
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a81(CState *_p) { L; [](int, int) { }(K, U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a83(CState *_p) { L; g_Sub[(K), U]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a84(CState *_p) { L; fg_Sub(U)[(K)]; } // C (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b01(CState *_p) { L; [&] { _p = fg_State(); }(); U; } // W at once
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b02(CState *_p) { L; U; [&] { _p = fg_State(); }(); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b03(CState *_p) { L; for (int i = 0; i < 2; ++i) { U; [&] { _p = fg_State(); }(); } } // W the second round
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b04(CState *_p) { L; while (g_b) { U; K; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b05(CState *_p) { L; do { U; K; } while (g_b); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b06(CState *_p) { L; t: U; K; if (g_b) goto t; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b07(CState *_p) { L; for (; g_b; K) U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b08(CState *_p) { L; for (; U; ) K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b09(CState *_p) { L; for (int i = 0; i < 2; ++i) { U; K; break; } } // C never a second round (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b10(CState *_p) { L; int ar[2]; for (int i : ar) { (void)i; U; K; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b11(CState *_p) { L; for (int i = 0; i < 2; ++i) { if (i) { U; } else { K; } } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b12(CState *_p) { L; for (int i = 0; i < 2; ++i) { U; if (g_b) { K; break; } } } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b13(CState *_p) { L; for (int i = 0; i < 2; ++i) { U; if (g_b) { K; continue; } break; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b14(CState *_p) { L; for (int i = 0; i < 2; ++i) fg_Two(U, 1), K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b15(CState *_p) { L; g_a[U] = [&] { if (g_b) return 2; _p = fg_State(); return 1; }(); } // W two returns
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b16(CState *_p) { L; g_a[U] = [&] { if (g_b) { _p = fg_State(); return 2; } return 1; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b17(CState *_p) { L; g_a[U] = [&] { _p = fg_State(); return CTwo{1, 2}; }().m_a; } // W a class given back
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b18(CState *_p) { L; g_a[U] = [&]() -> int & { _p = fg_State(); return g_n; }(); } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b19(CState *_p) { L; g_a[U] = fg_R([&] { _p = fg_State(); return CRes{1}; }()); } // W an object with an end
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b20(CState *_p) { L; g_a[U] = [&] { try { _p = fg_State(); } catch (...) { return 3; } return 1; }(); } // W try
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b21(CState *_p) { L; g_a[U] = [&](CState *&q) { q = fg_State(); return 1; }(_p); } // W given by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b22(CState *_p) { L; g_a[U] = [&](auto &q) { q = fg_State(); return 1; }(_p); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b23(CState *_p) { L; g_a[U] = [](CState *&q) { q = fg_State(); return 1; }(_p); } // W no capture
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b24(CState *_p) { L; g_a[U] = [&q = _p] { q = fg_State(); return 1; }(); } // W a capture by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b25(CState *_p) { L; g_a[U] = [&] { return [&] { _p = fg_State(); return 1; }(); }(); } // W one in one
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b26(CState *_p) { L; g_a[U] = [&] { return fg_One([&] { _p = fg_State(); return 1; }()); }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b27(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; g_a[U] = c(); } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b28(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; fg_Two(U, c()); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b29(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; fg_Two(c(), U); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b30(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; U; c(); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b31(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; for (int i = 0; i < 2; ++i) { U; c(); } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b32(CState *_p) { L; auto c = [&](CState *&q) { q = fg_State(); return 1; }; g_a[U] = c(_p); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b33(CState *_p) { L; auto c = [&] { _p = fg_State(); return 1; }; auto d = [&] { return c(); }; g_a[U] = d(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b34(CState *_p) { L; g_a[U] = (([&] { _p = fg_State(); return 1; }))(); } // W in parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b35(CState *_p) { L; g_a[U] = ([&] { _p = fg_State(); return 1; }).operator()(); } // W by its operator
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b36(CState *_p) { L; g_a[U] = (*+[](CState **q) { *q = fg_State(); return 1; })(&_p); } // W by a pointer to a function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b37(CState *_p) { L; g_a[U] = (short)-K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b38(CState *_p) { L; g_a[U] = ({ K; }); } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b39(CState *_p) { L; g_a[U] = ({ _p = fg_State(); 1; }); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b40(CState *_p) { L; g_a[U] = (_p = fg_State(), 1); } // W without a closure
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b41(CState *_p) { L; g_a[U] = g_b ? K : 2; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b42(CState *_p) { L; g_a[U] = !(g_b && K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b43(CState *_p) { L; g_a[U] = [&](int) { _p = fg_State(); return 1; }(fg_One(2)); } // W an argument
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b44(CState *_p) { L; g_a[([&](CMap &m) { m.f_Clear(); return 1; }(_p->m_Items))] = K; } // W both at once
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b45(CState *_p) { L; fg_Two([&](CMap &m) { m.f_Clear(); return 1; }(_p->m_Items), K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b46(CState *_p) { L; [&](CMap &m) { m.f_Clear(); return 1; }(_p->m_Items); K; } // W false: its argument is taken first
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b47(CState *_p) { L; [&](CMap &m) { _p = fg_State(); m.f_Clear(); return 1; }(_p->m_Items); } // W false: its argument is taken first
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b48(CState *_p) { L; [&](CMap &m, int) { m.f_Clear(); return 1; }(_p->m_Items, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b49(CState *_p) { L; g_a[U] = ^{ return 1; }() + K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b50(CState *_p) { L; auto r = [&]() -> CState *& { _p = fg_State(); return _p; }; l(r()->m_Items); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b51(CState *_p) { L; l([&] { _p = fg_State(); return _p; }()->m_Items); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b52(CState *_p) { L; l((K, _p)->m_Items); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b53(CState *_p) { L; g_a[U] = [&] { struct CG { CState *&m_r; ~CG() { m_r = fg_State(); } } g{_p}; return 1; }(); } // W at its end
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b54(CState *_p) { L; try { U; throw 1; } catch (...) { K; } } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b55(CState *_p) { L; try { K; } catch (...) { U; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b56(CState *_p) { L; try { if (K) throw 1; } catch (...) { U; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b57(CState *_p) { L; g_a[U] = [&] { _p = fg_State(); return 1; }() + [&] { return 2; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b58(CState *_p) { L; g_a[U] = [&] { return 2; }(), K; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH b59(CState *_p) { L; g_a[U] = [_p]() mutable { _p = fg_State(); return 1; }(); } // W false: its own copy
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b60(CState *_p) { L; if (g_b) { K; } else { U; } } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH i1(CState *_p) { L; int x = 0, y = 0; fg_I2(x, y, &_p); U; } // W two pieces, summed
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i2(CState *_p) { L; int x[2]; fg_I2(x[0], x[1], &_p); *(*(CState ***)x) = fg_State(); U; } // W two pieces of an address
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i3(CState *_p) { L; struct { int a, b; } s; fg_I2(s.a, s.b, &_p); **(CState ***)&s = fg_State(); U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i4(CState *_p) { L; int x[2]; fg_ToInt(x[0], &_p); **(CState ***)x = fg_State(); U; } // W one number that is the first of two
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i5(CState *_p) { L; unsigned x = 0; fg_Lo(x, &_p); fg_Hi(x, &_p); U; } // W two calls, summed
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i6(CState *_p) { L; unsigned x[2]; fg_Lo(x[0], &_p); fg_Hi(x[1], &_p); **(CState ***)x = fg_State(); U; } // W two calls
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i7(CState *_p) { L; bool b; fg_LookAt(_p, "x", 1, &b); U; } // W an ordinary call with bool *
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i8(CState *_p) { L; int n = 0; fg_IP(_p, &n); U; } // W the same with int *: false
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i9(CState *_p) { L; int n = 0; fg_IP2(&_p, &n); U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH ia(CState *_p) { L; float f; fg_Fl(&f, &_p); U; } // W float *
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH ib(CState *_p) { L; long n; fg_LongR(n, &_p); *(CState **)n = fg_State(); U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH ic(CState *_p) { L; int n; int const *p = &n; fg_IC(p, &_p); U; } // C to const
};
