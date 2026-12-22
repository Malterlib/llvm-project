// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// The exemptions of a call that is given the address of a phase function's pointer parameter, form by form: an operand that is seen whole
// and can take nothing, a truth value that is only tested, one narrow number (R228). W: reported, C: clean.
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
struct COpen { virtual void f_L(CState *const *_pp) const; int m_n; }; struct CMutH : COpen { mutable CState *const *m_p; }; struct CBs { int m_n; }; struct CBd : CBs { mutable CState *const *m_p; }; struct CPlainC { int m_n; void f_L(CState *const *_pp) const; bool f_B(CState *const *_pp) const; }; struct CTagE { };
void fg_WO(COpen const &, CState *const *); void fg_WB(CBs const &, CState *const *); void fg_WP(CPlainC const &, CState *const *); void fg_WT(CTagE, CState *const *); template <typename F> void fg_CbV(F _f, CState *const *_pp); template <typename F> void fg_CbC(F const &_f, CState *const *_pp); template <typename F> void fg_CbR(CState *const &_p, F const &_f);
void fg_NL(unsigned long _n, CState *const *); void fg_NLR(unsigned long const &_n, CState *const *); void fg_NI(int _n, CState *const *); void fg_NV(void const *_p, CState *const *); bool fg_Bit(CState *const *, int); void fg_Bits(CState *const *, int, bool &); struct CBf { unsigned m_a : 16; unsigned m_b : 16; unsigned m_c; }; void fg_Un(unsigned &, CState *const *); void fg_En(unsigned &, unsigned, CState *const *); void fg_Ell(CState *const *, ...); void fg_Thr(CState *const *); struct CBoolW { bool m_b; }; CBoolW fg_BW(CState *const *); bool const &fg_BR(CState *const *); struct CNumOp { unsigned m_n; operator unsigned &(); }; enum class EN : unsigned { a }; void fg_EnR(EN &, CState *const *); void fg_Two2(unsigned &, unsigned const &, CState *const *); void fg_Ha(CState *const *, void (CState::*)()); void fg_Blk(CState *const *, void (^)(CState *const *)); template <typename T> void fg_Any(CState *const *, T const &); struct CIncT; void fg_Inc(CState *const *, CIncT const &); extern CIncT &g_Inc; struct CStat { static CState *const *ms_p; int m_n; void f_S(CState *const *_pp) const; }; union CUn { int m_n; mutable int m_k; }; struct CFnO { void operator () (CState *const *q) const { *const_cast<CState **>(q) = fg_State(); } }; struct CVb : virtual CBs { int m_k; };
void fg_LongT(CState *const *, long); extern unsigned g_uN; struct CMapO { bool operator == (CState *const &) const; }; bool operator == (CState *const &, CMapO const &);
struct CApp : CPhaseActor
{
	PH k01(CState *_p) { L; CMutH h; fg_WO(h, &_p); *const_cast<CState **>(h.m_p) = fg_State(); U; } // W 3: an open class to const
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k02(CState *_p) { L; CBd h; fg_WB(h, &_p); *const_cast<CState **>(h.m_p) = fg_State(); U; } // W 3: the base of a wider object
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k03(CState *_p) { L; fg_CbV([](CState *const *q) { *const_cast<CState **>(q) = fg_State(); }, &_p); U; } // W 3: a closure without captures by value
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k04(CState *_p) { L; fg_CbC([](CState *const *q) { *const_cast<CState **>(q) = fg_State(); }, &_p); U; } // W 3: to const
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k05(CState *_p) { L; fg_CbR(_p, [](CState *const &q) { const_cast<CState *&>(q) = fg_State(); }); U; } // W 3: by reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k06(CState *_p) { L; fg_CbC(CFnO{}, &_p); U; } // W 3: a function object without members
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k07(CState *_p) { L; CKeep k(nullptr); fg_NL((unsigned long)&k, &_p); *const_cast<CState **>(k.m_p) = fg_State(); U; } // W 3: an address given as a number
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k08(CState *_p) { L; CKeep k(nullptr); fg_NLR((unsigned long)&k, &_p); *const_cast<CState **>(k.m_p) = fg_State(); U; } // W 3: a number to const
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k09(CState *_p) { L; fg_NI(3, &_p); U; } // C 3: a narrow number
	PH k10(CState *_p) { L; CMutH h; ((COpen const &)h).f_L(&_p); *const_cast<CState **>(h.m_p) = fg_State(); U; } // W 3: a const function of an open class
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k11(CState *_p) { L; CPlainC c{}; c.f_L(&_p); U; } // C 3: a const function of a class with a number
	PH k12(CState *_p) { L; CPlainC c{}; if (c.f_B(&_p)) return; U; } // C 2 and 3
	PH k13(CState *_p) { L; fg_Inc(&_p, g_Inc); U; } // W 3: only declared
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k14(CState *_p) { L; fg_Blk(&_p, ^(CState *const *q) { *const_cast<CState **>(q) = fg_State(); }); U; } // W 3: a block
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k15(CState *_p) { L; fg_Ha(&_p, nullptr); U; } // W 3: a pointer to a member function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k16(CState *_p) { L; fg_Ell(&_p, 1); U; } // W 3: an ellipsis
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k17(CState *_p) { L; try { fg_Thr(&_p); } catch (CState *const *q) { *const_cast<CState **>(q) = fg_State(); } U; } // C a call that is only given a const view and says nothing: thrown out
	PH k18(CState *_p) { L; CStat c{}; c.f_S(&_p); *const_cast<CState **>(CStat::ms_p) = fg_State(); U; } // C the same: into a static member
	PH k19(CState *_p) { L; CVb c{}; fg_Any(&_p, c); U; } // C 3: a virtual base
	PH k20(CState *_p) { L; fg_Any(&_p, _p); U; } // W 3: the parameter value beside it, changeable behind
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k21(CState *_p) { L; fg_NV(&g_n, &_p); U; } // W price: what a pointer to void is to isn't seen
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m01(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 64; ++i) n |= (fg_Bit(&_p, i) ? 1ul : 0ul) << i; **(CState ***)n = fg_State(); U; } // W 2: chosen by it and stored
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m02(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 64; ++i) if (fg_Bit(&_p, i)) n |= 1ul << i; **(CState ***)n = fg_State(); U; } // W 2: tested, and what it says stored
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m03(CState *_p) { L; bool a[64]; for (int i = 0; i < 64; ++i) a[i] = fg_Bit(&_p, i) && true; U; } // W 2: an and, stored
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m04(CState *_p) { L; int n = 0; while (fg_Bit(&_p, n)) ++n; U; } // C 2: a loop condition
	PH m05(CState *_p) { L; bool b = fg_Bit(&_p, 1); (void)b; U; } // W 2: stored once
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m06(CState *_p) { L; int n = fg_Bit(&_p, 1); (void)n; U; } // W 2: stored by a conversion
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m07(CState *_p) { L; if (fg_BW(&_p).m_b) return; U; } // W 2: in an object
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m08(CState *_p) { L; if (fg_BR(&_p)) return; U; } // W 2: a reference to one
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m09(CState *_p) { L; if (!fg_Bit(&_p, 1) || g_b) return; U; } // C 2: not, or
	PH m10(CState *_p) { L; switch (fg_Bit(&_p, 1)) { default: ; } U; } // W 2: a switch
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m11(CState *_p) { L; int n = ({ fg_Bit(&_p, 1); }); (void)n; U; } // W 2: the last of a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m12(CState *_p) { L; if (bool b = fg_Bit(&_p, 1)) { g_n = b; } U; } // W 2: named in a condition
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m13(CState *_p) { L; g_n = fg_Bit(&_p, 1) ? 1 : 2; U; } // C chosen once
	PH m14(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 64; ++i) { n <<= 1; fg_Bit(&_p, i) ? ++n : n; } **(CState ***)n = fg_State(); U; } // W 2: a conditional that is dropped
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m15(CState *_p) { L; unsigned long n = 0; for (int i = 0; i < 64; ++i) fg_Bit(&_p, i) && (n |= 1ul << i); **(CState ***)n = fg_State(); U; } // W 2: an and that is dropped
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH m16(CState *_p) { L; return (void)fg_Bit(&_p, 1); } // C 2: dropped
	PH m17(CState *_p) { L; for (; fg_Bit(&_p, 1); ) break; do ; while (fg_Bit(&_p, 2)); U; } // C 2
	PH p01(CState *_p) { L; CBf b{}; b.m_a = 1; unsigned n = 0; fg_Un(n, &_p); (void)n; U; } // C 1: one
	PH p02(CState *_p) { L; unsigned n = 0; fg_Un(n, &_p); fg_Un(n, &_p); U; } // W 1: twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p03(CState *_p) { L; unsigned n = 0; for (int i = 0; i < 2; ++i) fg_En(n, i, &_p); U; } // W 1: in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p04(CState *_p) { L; unsigned n = 0; auto f = [&](int i) { fg_En(n, i, &_p); }; f(0); f(1); U; } // W 1: in a closure run twice
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p05(CState *_p) { L; unsigned n = 0; int i = 0; t: fg_En(n, i, &_p); if (++i < 2) goto t; U; } // W 1: a label
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p06(CState *_p) { L; unsigned n = 0, m = 0; auto &r = _p; fg_Un(n, &r); fg_Un(m, &_p); U; } // W 1: by another name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p07(CState *_p) { L; CBf b; fg_Un(b.m_c, &_p); U; } // W 1: a member
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p08(CState *_p) { L; unsigned a[2]; auto &r = a[0]; fg_Un(r, &_p); U; } // W 1: an element by a name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p09(CState *_p) { L; unsigned a[2]; auto [x, y] = a; fg_Un(x, &_p); fg_Un(y, &_p); U; } // W 1: bindings
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p10(CState *_p) { L; unsigned a[2]; auto &[x, y] = a; fg_Un(x, &_p); U; } // W 1: one binding
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p11(CState *_p) { L; fg_Un(g_uN, &_p); U; } // C 1: a global
	PH p12(CState *_p) { L; static unsigned s_n; fg_Un(s_n, &_p); U; } // C 1: a static
	PH p13(CState *_p) { L; EN e; fg_EnR(e, &_p); U; } // C 1: an enumeration
	PH p14(CState *_p) { L; CNumOp o; fg_Un(o, &_p); U; } // W 1: what a conversion gives
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p15(CState *_p) { L; unsigned n = 0; fg_Two2(n, n, &_p); U; } // C 1: the same beside it to const
	PH p16(CState *_p) { L; unsigned n = 0, m = 0; [&](CState *const *q) { fg_Un(n, q); }(&_p); fg_Un(m, &_p); U; } // W 1: one in a closure called at once, one beside it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p17(CState *_p) { L; unsigned n = 0; [&](CState *const *q) { fg_Un(n, q); }(&_p); U; } // W price: in a closure, which can run again
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p18(CState *_p) { L; unsigned n = 0; fg_Un(n, &_p); if (fg_Bit(&_p, 1)) return; U; } // C 1 and 2
	PH p19(CState *_p) { L; unsigned n = 0, m = 0; if (g_b) fg_Un(n, &_p); else fg_Un(m, &_p); U; } // W  1: one of two
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p20(CState *_p) { L; unsigned n = 0; CState *const *q = &_p; fg_Un(n, q); CState *const *r = q; unsigned m; fg_Un(m, r); U; } // W 1: names of names
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p21(CState *_p) { L; unsigned n = 0; fg_Un(*&n, &_p); U; } // W 1: by its address
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH p22(CState *_p) { L; unsigned n = 0; fg_Un((unsigned &)n, &_p); U; } // W  1: a cast
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH s01(CState *_p) { L; CMapO o; if (_p == o) return; if (o == _p) return; U; } // C comparisons
	PH s02(CState *_p) { L; __builtin_prefetch(&_p); U; } // C a builtin that gives nothing back
};
