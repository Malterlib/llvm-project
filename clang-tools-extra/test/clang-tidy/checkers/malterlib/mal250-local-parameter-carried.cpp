// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A call that is given the address of a phase function's pointer parameter can carry it away in what it gives back or is given: reported,
// but for the exemptions, each with its pins at the end (R228). W: reported, C: clean.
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
struct CH4 { unsigned m; void f_T(CState *const *_pp); void f_TC(CState *const *_pp) const; }; struct CB4 { unsigned m_a; void f_T(CState *const *_pp); }; struct CD8 : CB4 { unsigned m_b; }; void fg_B4(CB4 &_b, CState *const *_pp); struct CW2 { CH4 m_x, m_y; };
CState *const *fg_SameA(CState *const *_pp, unsigned &_a); CState *const &fg_SameR(CState *const &_p, unsigned &_a); unsigned fg_Half(CState *const *_pp, int _i); unsigned fg_HalfR(CState *const &_r, int _i); unsigned fg_HalfV(CState *_p, int _i); bool fg_Bit(CState *const *_pp, int _i); void fg_BitTo(bool &_b, CState *const *_pp, int _i); bool fg_Is(CState *const *_pp);
void fg_48(unsigned &, unsigned short &, CState *const *); struct CPk1 { unsigned m_a; }; CPk1 fg_Pk(CState *const *_pp, int); CPieces fg_Both(CState *const *_pp); struct CBf { unsigned m_a : 20; unsigned m_b : 12; }; CBf fg_Bf(CState *const *_pp, int); enum EE : unsigned { mc_E }; void fg_En(EE &, EE &, CState *const *); void fg_Ch(char &, CState *const *, int); void fg_Fl2(float &, float &, CState *const *); void fg_Db(double &, CState *const *); void fg_Ba(bool (&)[64], CState *const *); void fg_Ba8(bool (&)[8], CState *const *, int); union CU4 { unsigned m_a; float m_f; }; void fg_U4(CU4 &, CU4 &, CState *const *); struct CPtrN { unsigned *m_p; }; void fg_Pn(CPtrN const &, CState *const *); void fg_Pn2(CPtrN, CPtrN, CState *const *); extern "C" void *memcpy(void *, void const *, __SIZE_TYPE__); namespace std { template <typename A, typename B> struct tuple2 { A a; B b; tuple2 &operator = (CPieces const &); }; template <typename A, typename B> tuple2<A &, B &> tie(A &, B &); } struct CEl { unsigned m_n; unsigned m_k[2]; }; struct CNo2 { unsigned m_n; CNo2(CState *const &_r); }; struct CBoth2 { unsigned m_a, m_b; CBoth2(CState *const &_r); }; extern unsigned g_h[2]; unsigned &fg_Num(); template <typename T> struct TCArr { T m_x[2]; T &operator [] (int); }; void fg_Rf(unsigned &&, unsigned &&, CState *const *); void fg_At(_Atomic(unsigned) &, _Atomic(unsigned) &, CState *const *); void fg_Out3(unsigned &, unsigned &, unsigned &, CState *); struct CCo { unsigned f_A(CState *const *_pp) const; }; extern CCo g_Co; void fg_Two2(CState *const *, unsigned &, CState *const *); struct CFn2 { unsigned operator () (CState *const *_pp, int); };
void fg_LoW(unsigned long &, CState *const *); struct CConst { int m_a; double m_b; }; extern CConst const g_cs; void fg_LookAt2(CState *const *_pp, char const *, int, double, CConst const &); void fg_Length(CState *const *_pp, unsigned long _n); struct CNone { }; bool operator == (CState *const &, CNone);
struct CApp : CPhaseActor
{
	PH a01(CState *_p) { L; CH4 s[2]; s[0].f_T(&_p); **(CState ***)&s = fg_State(); U; } // W the object is an element: this + 1
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a02(CState *_p) { L; CD8 s; s.f_T(&_p); **(CState ***)&s = fg_State(); U; } // W the object is a base of a wider one
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a03(CState *_p) { L; CD8 s; fg_B4(s, &_p); **(CState ***)&s = fg_State(); U; } // W a reference to its base
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a04(CState *_p) { L; CH4 s[2]; s[0].f_T(&_p); s[1].f_T(&_p); **(CState ***)&s = fg_State(); U; } // W two objects
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a05(CState *_p) { L; CW2 s; s.m_x.f_T(&_p); s.m_y.f_T(&_p); **(CState ***)&s = fg_State(); U; } // W two members
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH a06(CState *_p) { L; CH4 s; s.f_T(&_p); U; } // W one number, but not one of the exemptions
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b01(CState *_p) { L; unsigned a, b; CState *const *q = fg_SameA(&_p, a); fg_Lo(b, q); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W a call that gives it on and takes a half
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b02(CState *_p) { L; unsigned a, b; fg_Lo(b, fg_SameA(&_p, a)); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W the same at once
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b03(CState *_p) { L; unsigned a, b; fg_Lo(b, &fg_SameR(_p, a)); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b04(CState *_p) { L; unsigned a, b; CState *const &r = fg_SameR(_p, a); fg_Lo(b, &r); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W by a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b05(CState *_p) { L; unsigned a, b; CState *const *q = fg_SameA(fg_SameA(&_p, a), b); (void)q; **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH b06(CState *_p) { L; unsigned a; CState *const *q = fg_SameA(&_p, a); (void)q; U; } // W once: it says all
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c01(CState *_p) { L; unsigned a = fg_Half(&_p, 0), b = fg_Half(&_p, 1); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W numbers given back
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c02(CState *_p) { L; unsigned a = fg_HalfR(_p, 0), b = fg_HalfR(_p, 1); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W by reference to const: its address
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c03(CState *_p) { L; unsigned a = fg_HalfV(_p, 0), b = fg_HalfV(_p, 1); (void)a; (void)b; U; } // C its value: the object, not the name
	PH c04(CState *_p) { L; CPk1 a = fg_Pk(&_p, 0), b = fg_Pk(&_p, 1); **(CState ***)(((unsigned long)a.m_a << 32) | b.m_a) = fg_State(); U; } // W a struct with a half, twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c05(CState *_p) { L; CPieces s = fg_Both(&_p); **(CState ***)&s = fg_State(); U; } // W a struct of two
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c06(CState *_p) { L; CBf a = fg_Bf(&_p, 0), b = fg_Bf(&_p, 1); (void)a; (void)b; U; } // W bit-fields
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c07(CState *_p) { L; unsigned a, b; std::tie(a, b) = fg_Both(&_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W tie
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c08(CState *_p) { L; CNo2 a(_p), b(_p); **(CState ***)(((unsigned long)a.m_n << 32) | b.m_n) = fg_State(); U; } // W two objects made of it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c09(CState *_p) { L; CBoth2 s(_p); **(CState ***)&s = fg_State(); U; } // W one made with two
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c10(CState *_p) { L; unsigned a = g_Co.f_A(&_p), b = g_Co.f_A(&_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W a const function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c11(CState *_p) { L; CFn2 f; unsigned a = f(&_p, 0), b = f(&_p, 1); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W a functor
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c12(CState *_p) { L; if (fg_Half(&_p, 0) == 1) return; U; } // W one number, but not one of the exemptions
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d01(CState *_p) { L; bool s[64]; for (int i = 0; i < 64; ++i) s[i] = fg_Bit(&_p, i); U; } // W a bit each time round (R203)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d02(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 64; ++i) n |= (unsigned long)fg_Bit(&_p, i) << i; **(CState ***)n = fg_State(); U; } // W the same into a number
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d03(CState *_p) { L; bool s[64]; for (int i = 0; i < 64; ++i) fg_BitTo(s[i], &_p, i); U; } // W by reference to an element
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d04(CState *_p) { L; while (fg_Is(&_p)) { } U; } // C a test in a loop, as decided
	PH d05(CState *_p) { L; bool s[64]; fg_Ba(s, &_p); U; } // W an array of bool
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d06(CState *_p) { L; bool s[8]; fg_Ba8(s, &_p, 0); U; } // W eight bytes
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d07(CState *_p) { L; bool b; for (int i = 0; i < 64; ++i) { fg_BitTo(b, &_p, i); g_n |= b << i; } U; } // W one bool, each time
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH d08(CState *_p) { L; bool b0 = fg_Bit(&_p, 0); (void)b0; bool b1 = fg_Bit(&_p, 1); (void)b1; bool b2 = fg_Bit(&_p, 2); (void)b2; bool b3 = fg_Bit(&_p, 3); (void)b3; bool b4 = fg_Bit(&_p, 4); (void)b4; bool b5 = fg_Bit(&_p, 5); (void)b5; bool b6 = fg_Bit(&_p, 6); (void)b6; bool b7 = fg_Bit(&_p, 7); (void)b7; bool b8 = fg_Bit(&_p, 8); (void)b8; bool b9 = fg_Bit(&_p, 9); (void)b9; bool b10 = fg_Bit(&_p, 10); (void)b10; bool b11 = fg_Bit(&_p, 11); (void)b11; bool b12 = fg_Bit(&_p, 12); (void)b12; U; } // W thirteen bits (R203: more than twelve)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e01(CState *_p) { L; unsigned a; unsigned short b; fg_48(a, b, &_p); **(CState ***)(((unsigned long)b << 32) | a) = fg_State(); U; } // W 48 bits, all that an address has here
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e02(CState *_p) { L; EE a, b; fg_En(a, b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W enums
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e03(CState *_p) { L; char s[8]; for (int i = 0; i < 8; ++i) fg_Ch(s[i], &_p, i); **(CState ***)&s = fg_State(); U; } // W a char each time
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e04(CState *_p) { L; char s[8]; fg_Ch(s[0], &_p, 0); **(CState ***)&s = fg_State(); U; } // W one element
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e05(CState *_p) { L; float s[2]; fg_Fl2(s[0], s[1], &_p); **(CState ***)&s = fg_State(); U; } // W floats
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e06(CState *_p) { L; float a, b; fg_Fl2(a, b, &_p); U; } // W floats apart
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e07(CState *_p) { L; double s; fg_Db(s, &_p); **(CState ***)&s = fg_State(); U; } // W a double
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e08(CState *_p) { L; CU4 a, b; fg_U4(a, b, &_p); **(CState ***)(((unsigned long)a.m_a << 32) | b.m_a) = fg_State(); U; } // W unions
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e09(CState *_p) { L; unsigned a, b; CPtrN x{&a}; fg_Pn(x, &_p); U; } // W a pointer to a number in an object
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e10(CState *_p) { L; unsigned a, b; fg_Pn2(CPtrN{&a}, CPtrN{&b}, &_p); U; } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e11(CState *_p) { L; CState *const *pp = &_p; unsigned a, b; memcpy(&a, &pp, 4); memcpy(&b, (char *)&pp + 4, 4); **(CState ***)(((unsigned long)b << 32) | a) = fg_State(); U; } // W half of the pointer copied
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e12(CState *_p) { L; _Atomic(unsigned) a, b; fg_At(a, b, &_p); U; } // W atomics
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e13(CState *_p) { L; fg_Rf(1u, 2u, &_p); U; } // W temporaries
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f01(CState *_p) { L; CEl s[2]; CEl *q = s; fg_Lo(q->m_n, &_p); **(CState ***)&s = fg_State(); U; } // W a member of an element by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f02(CState *_p) { L; CEl s[2]; fg_Lo(s[0].m_n, &_p); **(CState ***)&s = fg_State(); U; } // W a member of an element
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f03(CState *_p) { L; CEl s; fg_Lo(s.m_k[0], &_p); **(CState ***)s.m_k = fg_State(); U; } // W an element of a member
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f04(CState *_p) { L; CEl s; CEl *q = &s; fg_Lo(q->m_k[0], &_p); **(CState ***)s.m_k = fg_State(); U; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f05(CState *_p) { L; unsigned s[2]; unsigned &r = s[0]; fg_Lo(r, &_p); **(CState ***)&s = fg_State(); U; } // W a reference to an element
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f06(CState *_p) { L; unsigned s[2]; auto &[x, y] = s; fg_Lo(x, &_p); **(CState ***)&s = fg_State(); U; } // W a binding of an element
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f07(CState *_p) { L; TCArr<unsigned> s; fg_Lo(s[0], &_p); **(CState ***)&s = fg_State(); U; } // W an element of a class
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f08(CState *_p) { L; fg_Lo(g_h[0], &_p); **(CState ***)g_h = fg_State(); U; } // W a global array
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f09(CState *_p) { L; fg_Lo(fg_Num(), &_p); U; } // W a number by a function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f10(CState *_p) { L; unsigned s[2]; unsigned *q = s; fg_Lo(*q, &_p); **(CState ***)&s = fg_State(); U; } // W *q
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f11(CState *_p) { L; unsigned s[2]; unsigned (&r)[2] = s; fg_Lo(r[1], &_p); **(CState ***)&s = fg_State(); U; } // W a reference to the array
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f12(CState *_p) { L; unsigned s[2]; for (unsigned &e : s) fg_Lo(e, &_p); **(CState ***)&s = fg_State(); U; } // W a range-for
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH f13(CState *_p) { L; unsigned a; fg_Lo(a, &_p); U; } // C one number
	PH g01(CState *_p) { L; unsigned a, b; CState *const &r = _p; fg_Lo(a, &_p); fg_Hi(b, &r); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W two names
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g02(CState *_p) { L; unsigned a, b; CState *const &r = _p; fg_Lo(a, &_p); fg_Hi(b, &r); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); l(r->m_Items); } // W used by the other name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g03(CState *_p) { L; unsigned a, b; CState *const *q = &_p; fg_Lo(a, q); fg_Hi(b, q); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g04(CState *_p) { L; unsigned a, b; CState *const *q = &_p; CState *const *r = q; fg_Lo(a, q); fg_Hi(b, r); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W two pointers
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g05(CState *_p) { L; unsigned a, b; [&] { fg_Lo(a, &_p); }(); fg_Hi(b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W one in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g06(CState *_p) { L; unsigned a, b; auto k = [&](unsigned &_o, CState *const *_q) { fg_Lo(_o, _q); }; k(a, &_p); k(b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W a closure called twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g07(CState *_p) { L; unsigned a, b; if (g_b) fg_Lo(a, &_p); else fg_Hi(a, &_p); fg_Hi(b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g08(CState *_p) { L; unsigned a; for (int i = 0; i < 2; ++i) fg_Lo(a, &_p); U; } // W the same number twice: decided W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g09(CState *_p) { L; unsigned a, b; fg_Lo(a, &_p); U; fg_Hi(b, &_p); } // W the use before the second half
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g10(CState *_p) { L; unsigned a, b; CState *q = _p; fg_Lo(a, &q); fg_Hi(b, &_p); U; } // C two names of two pointers
	PH g11(CState *_p) { L; fg_Out3(g_h[0], g_h[1], g_h[0], _p); U; } // C its value
	PH g12(CState *_p) { L; unsigned a, b; fg_Lo(a, &_p); int i = 0; again: if (i++ < 1) goto again; U; } // W a label in the function: all
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g13(CState *_p) { L; CState *q = _p; unsigned a, b; fg_Pc(a, b, &q); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); l(q->m_Items); } // W a local name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g14(CState *_p) { L; unsigned a = fg_Half(&_p, 0); if (g_b) { unsigned b = fg_Half(&_p, 1); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } } // W in a branch
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g15(CState *_p) { L; unsigned a, b; fg_Two2(&_p, a, &_p); fg_Lo(b, &_p); **(CState ***)(((unsigned long)a << 32) | b) = fg_State(); U; } // W given twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g16(CState *_p) { L; (void)fg_Count(_p); (void)fg_Count(_p); U; } // W two counts of it by reference: decided W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g17(CState *_p) { L; fg_Look(_p); fg_LookP(&_p); fg_Look(_p); U; } // C lent
	// THE EXEMPTIONS. One narrow number by reference, alone: a part of the address is none.
	PH x01(CState *_p) { L; unsigned a; fg_Lo(a, &_p); U; } // C
	PH x02(CState *_p) { L; unsigned a; unsigned &r = a; fg_Lo(r, &_p); U; } // C by its name
	PH x03(CState *_p) { L; unsigned a, b; fg_Lo(a, &_p); fg_Lo(b, &_p); U; } // W beside another
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x04(CState *_p) { L; unsigned a; for (int i = 0; i < 2; ++i) fg_Lo(a, &_p); U; } // W another each round
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x05(CState *_p) { L; unsigned a[2]; fg_Lo(a[0], &_p); U; } // W the first of an array
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x06(CState *_p) { L; struct { unsigned a, b; } s; fg_Lo(s.a, &_p); U; } // W a member of more
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x07(CState *_p) { L; unsigned long a; fg_LoW(a, &_p); U; } // W as wide as a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A truth value that is only tested or dropped.
	PH x11(CState *_p) { L; if (!fg_Is(&_p) && g_b) return; U; } // C
	PH x12(CState *_p) { L; while (fg_Is(&_p)) { } fg_Is(&_p); (void)fg_Is(&_p); U; } // C
	PH x13(CState *_p) { L; g_b = fg_Is(&_p); U; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x14(CState *_p) { L; int n = fg_Is(&_p) ? 1 : 0; (void)n; U; } // C tested
	PH x15(CState *_p) { L; int n = fg_Is(&_p); (void)n; U; } // W a number of it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x16(CState *_p) { L; if (fg_Half(&_p, 0)) return; U; } // W a number, also tested
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x17(CState *_p) { L; bool b = ({ fg_Is(&_p); }); (void)b; U; } // W given on by a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// Nothing given back, and the others to const, leading to nothing changeable.
	PH x21(CState *_p) { L; fg_LookAt2(&_p, "x", 1, 2.0, g_cs); U; } // C a text, numbers, an object of numbers
	PH x22(CState *_p) { L; fg_ToConst(nullptr, &_p); U; } // W a pointer to const that leads on
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x24(CState *_p) { L; fg_Length(&_p, sizeof(int)); U; } // W price: a number as wide as an address
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x25(CState *_p) { L; for (int i = 0; i < 2; ++i) if (fg_Is(&_p)) return; U; } // W price: tested in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x26(CState *_p, CConst const &_c) { L; fg_LookAt2(&_p, "x", 1, 2.0, _c); U; } // W price: what a reference is to isn't seen whole
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x23(CState *_p) { L; if (_p == CNone{}) return; U; } // C a comparison
};
