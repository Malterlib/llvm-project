// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A use and a change of a phase function's pointer parameter in the arguments of one subscript: in either order (R178).
// W: reported, C: clean.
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
	PH a82(CState *_p) { L; g_Sub[U, K]; } // W two subscripts
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f01(CState *_p) { L; g_Sub[U, X]; } // W two subscripts, no closure
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f02(CState *_p) { L; g_S3[U, 1, (K)]; } // W a pack
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH f03(CState *_p) { L; g_SS[U, (K)]; } // W static
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH s1(CState *_p) { L; fg_Sub(U)[1, X]; } // C the object first (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
};
