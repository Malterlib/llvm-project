// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The order of a use and a change in the arguments of every kind of call, and what several numbers can take of the address of a phase
// function's pointer parameter together (R178, R203). W: reported, C: clean.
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
struct CSub3 { template <typename ...T> int operator [] (T...); }; extern CSub3 g_S3; struct CSubS { static int operator [] (int, int); static int operator () (int, int); }; extern CSubS g_SS; int operator "" _q(unsigned long long); struct CB2 { CB2(int); }; struct CDer : CB2 { using CB2::CB2; CDer(int, int); }; struct CEx { int f_E(this CEx &, int, int); int operator () (this CEx &, int, int); }; extern CEx g_E; void fg_IF(CState *const &, int *); struct CPieces { unsigned m_a, m_b; }; void fg_Pc(unsigned &, unsigned &, CState *const *); void fg_P4(unsigned short &, unsigned short &, unsigned short &, unsigned short &, CState *const *); struct CHas2 { int m_x[2]; void f_K(int &, int &, CState *const *); }; void fg_Pack(CState *const *, auto &...a);
#define X (_p = fg_State(), 1)
unsigned fg_Half(CState *const *_pp, int _i); void fg_Part(unsigned &o_n, int _i, CState *const *_pp); bool fg_Is(CState *const *_pp);
struct CApp : CPhaseActor
{
	PH f04(CState *_p) { L; g_SS(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f05(CState *_p) { L; g_E(U, K); } // W explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f06(CState *_p) { L; g_E.f_E(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f07(CState *_p) { L; fg_Obj(U)[X]; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f08(CState *_p) { L; CDer d(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f09(CState *_p) { L; CCtor *q = new (fg_Arr() + U) CCtor(K); } // W placement and constructor
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f10(CState *_p) { L; (void)(g_a[U] == g_a[(K)]); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f11(CState *_p) { L; (void)((U, 1) * K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f12(CState *_p) { L; (void)CTwo{fg_Two(U, 1), K}; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f13(CState *_p) { L; fg_Two(fg_Take({1, U}).m_a, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f14(CState *_p) { L; CCtor a[2] = {CCtor(U), CCtor(K)}; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f15(CState *_p) { L; throw fg_Two(U, K); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f16(CState *_p) { L; int a = U, b = X; (void)a; (void)b; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f17(CState *_p) { L; if (int n = U; K) { } } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f18(CState *_p) { L; for (int i = U; K; ) break; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f19(CState *_p) { L; for (int i = 0; i < K; ++i) U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f20(CState *_p) { L; fg_Two(U, 1); fg_Two(1, K); } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f21(CState *_p) { L; g_a[U] = [&](int n) { while (n--) _p = fg_State(); return 1; }(3); } // W a loop in it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f22(CState *_p) { L; g_a[U] = [&](int n) { if (n) throw 1; _p = fg_State(); return 1; }(3); } // W a throw in it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f23(CState *_p) { L; g_a[U] = [&] { [&] { _p = fg_State(); }(); return CTwo{1, 2}; }().m_b; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f24(CState *_p) { L; g_a[U] = [&, n = fg_One(1)] { _p = fg_State(); return n; }(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f25(CState *_p) { L; CState *q = _p; g_a[l(q->m_Items)] = [&] { q = fg_State(); return 1; }(); } // W a local name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f26(CState *_p) { L; g_a[U] = [this, &_p] { _p = fg_State(); return 1; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f27(CState *_p) { L; g_a[([&] { return l(_p->m_Items); }())] = K; } // W the use in a closure at once
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f28(CState *_p) { L; g_a[([&] { return l(_p->m_Items); }())] = X; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f29(CState *_p) { L; auto u = [&] { return l(_p->m_Items); }; g_a[u()] = K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f30(CState *_p) { L; auto u = [&] { return l(_p->m_Items); }; u(); K; } // C  (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f31(CState *_p) { L; [&] { return l(_p->m_Items); }(); K; } // W false: one closure and then the other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f32(CState *_p) { L; [&] { return l(_p->m_Items); }() + K; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f33(CState *_p) { L; (void)(K << [&] { return l(_p->m_Items); }()); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f34(CState *_p) { L; for (int i = 0; i < 2; ++i) { [&] { return l(_p->m_Items); }(); K; } } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f35(CState *_p) { L; [&] { U; K; }(); } // W false: both in one closure
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f36(CState *_p) { L; [&] { K; U; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f37(CState *_p) { L; [&] { fg_Two(U, K); }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f38(CState *_p) { L; [&] { g_a[U] = K; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f39(CState *_p) { L; for (int i = 0; i < 2; ++i) [&] { U; K; }(); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f40(CState *_p) { L; g_a[U] = fg_One(([&] { _p = fg_State(); }(), 2)); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f41(CState *_p) { L; g_a[U] = fg_Two(1, [&] { _p = fg_State(); return 1; }()); } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH j1(CState *_p) { L; CPieces s; fg_Pc(s.m_a, s.m_b, &_p); **(CState ***)&s = fg_State(); U; } // W two halves
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH j2(CState *_p) { L; unsigned a, b; fg_Pc(a, b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W put together
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH j3(CState *_p) { L; unsigned short a, b, c, d; fg_P4(a, b, c, d, &_p); **(CState ***)(((unsigned long)a << 48) | ((unsigned long)b << 32) | ((unsigned long)c << 16) | d) = fg_State(); U; } // W four
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH j4(CState *_p) { L; CHas2 h; h.f_K(h.m_x[0], h.m_x[1], &_p); **(CState ***)h.m_x = fg_State(); U; } // W 
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH j5(CState *_p) { L; int a, b; fg_Pack(&_p, a, b); U; } // W a pack
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// What several numbers can take together, and one alone (R228).
	PH p01(CState *_p) { L; unsigned a = fg_Half(&_p, 0), b = fg_Half(&_p, 1); (void)a; (void)b; U; } // W two given back
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p02(CState *_p) { L; unsigned a = fg_Half(&_p, 0); (void)a; U; } // W one, but not one of the exemptions (R228)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p03(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 2; ++i) { unsigned a; fg_Part(a, i, &_p); n = n << 32 | a; } U; } // W one a round
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p04(CState *_p) { L; while (fg_Is(&_p)) fg_May(); U; } // C only asked
	PH p05(CState *_p) { L; struct { int m_n; } a[2]; fg_ToInt(a[0].m_n, &_p); (void)a; U; } // W in an element of an array
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p06(CState *_p, int &o_n) { L; fg_ToInt(o_n, &_p); U; } // W what it is bound to isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p07(CState *_p) { L; int n; int &r = n; fg_ToInt(r, &_p); U; } // C a name of one number
	PH p08(CState *_p) { L; int a[2]; int &r = a[0]; fg_ToInt(r, &_p); U; } // W a name of the first of two
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p09(CState *_p) { L; auto &r = _p; unsigned a, b; fg_Lo(a, &_p); fg_Hi(b, &r); U; } // W by two names
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p10(CState *_p) { L; auto k = [&] { unsigned a; fg_Lo(a, &_p); return a; }; k(); k(); U; } // W in a closure that can run again
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p11(CState *_p) { L; CNumber k(_p); (void)k; U; } // W an object made of it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
