// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A phase function's pointer parameter pointed elsewhere through what an operator or a call keeps of it, in what is evaluated, and by a
// closure however it is run (R178, R193, R202). W: reported, C: clean.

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
struct CApp : CPhaseActor
{
	TCFunction<void ()> mp_f;
	PH o1(CState *_p) { if (_p == CTag{}) return; L; l(_p->m_Items); } // W an operator that takes it changeably
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH o2(CState *_p) { auto e = (_p == CTg2{}); const_cast<CState *&>(e.m_r) = fg_State(); L; l(_p->m_Items); } // W a comparison that gives a view back
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH o3(CState *_p) { CEqP c; (void)(c == _p); *const_cast<CState **>(c.m_pp) = fg_State(); L; l(_p->m_Items); } // W a member comparison that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH o4(CState *_p) { CKeep k(nullptr); (void)(_p < k); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W a comparison that fills what is beside it
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH o5(CState *_p) { auto e = (_p <=> CTg2{}); const_cast<CState *&>(e.m_r) = fg_State(); L; l(_p->m_Items); } // W the same by <=>
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH o6(CState *_p) { if (_p != CTg2{}) return; L; l(_p->m_Items); } // C a plain one
	PH o7(CState *_p) { const_cast<CState *&>((_p == CTg2{}).m_r) = fg_State(); L; l(_p->m_Items); } // W at once
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH n1(CState *_p) { int a[4]; fg_ToInts(a, &_p); **(CState ***)a = fg_State(); L; l(_p->m_Items); } // W in numbers given by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH n2(CState *_p) { int a[4]; fg_ToInt2(a, &_p); **(CState ***)a = fg_State(); L; l(_p->m_Items); } // W the array
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH n3(CState *_p) { short a[4]; fg_ToShort(a, &_p); **(CState ***)a = fg_State(); L; l(_p->m_Items); } // W shorts
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH n4(CState *_p) { long n; fg_ToLong(&n, &_p); *(CState **)n = fg_State(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH n5(CState *_p) { int n = 0; fg_ToInt(n, &_p); (void)n; L; l(_p->m_Items); } // C a count
	PH n6(CState *_p) { fg_CbF([](CState *const *q) { *const_cast<CState **>(q) = fg_State(); }, &_p); L; l(_p->m_Items); } // W a function given beside it
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u1(CState *_p) { (void)typeid(fg_Poly(_p)); L; l(_p->m_Items); } // W typeid of a polymorphic object is evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u2(CState *_p) { (void)typeid((_p = fg_State())); L; l(_p->m_Items); } // C not evaluated
	PH u3(CState *_p) { int n = sizeof(int[(_p = fg_State(), g_b ? 3 : 4)]); (void)n; L; l(_p->m_Items); } // W? a variable array in sizeof is evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'u3' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or credited (DMibActorEntries)
	PH u4(CState *_p) { int a[(_p = fg_State(), g_b ? 3 : 4)]; (void)a; L; l(_p->m_Items); } // W in the size of a variable array
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'u4' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or credited (DMibActorEntries)
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u5(CState *_p) { using T = int[(_p = fg_State(), g_b ? 3 : 4)]; T a; (void)a; L; l(_p->m_Items); } // W? in a type name
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'u5' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or credited (DMibActorEntries)
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u6(CState *_p) { (void)_Generic((_p = fg_State()), CState *: 1, default: 2); L; l(_p->m_Items); } // W not evaluated: false, on every head
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u7(CState *_p) { (void)_Generic(1, int: (_p = fg_State(), 1), default: 2); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u8(CState *_p) { (void)__builtin_choose_expr(1, (_p = fg_State(), 1), 2); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH u9(CState *_p) { (void)alignof(CState); (void)noexcept(_p = fg_State()); L; l(_p->m_Items); } // C
	PH c01(CState *_p) { auto s = [&] { _p = fg_State(); }; mp_f = s; fg_May(); L; l(_p->m_Items); } // W kept, run by a call
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c02(CState *_p) { auto s = [&] { _p = fg_State(); }; auto s2 = s; s2(); L; l(_p->m_Items); } // W a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c03(CState *_p) { auto s = [&] { _p = fg_State(); }; [s] { s(); }(); L; l(_p->m_Items); } // W in another
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c04(CState *_p) { auto s = [&] { _p = fg_State(); }; auto &r = s; r(); L; l(_p->m_Items); } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c05(CState *_p) { auto s = [&] { _p = fg_State(); }; auto *q = &s; (*q)(); L; l(_p->m_Items); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c06(CState *_p) { auto s = [&] { _p = fg_State(); }; TCFunction<void ()> f = s; f(); L; l(_p->m_Items); } // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c07(CState *_p) { auto s = [&] { _p = fg_State(); }; fg_Run(s); L; l(_p->m_Items); } // W a runner
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c08(CState *_p) { auto s = [&] { _p = fg_State(); }; fg_Give(s); L; l(_p->m_Items); } // W given
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c09(CState *_p) { auto s = [&] { _p = fg_State(); }; fg_Keep(s); L; l(_p->m_Items); } // W given to an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c10(CState *_p) { auto m = [&] { return [&] { _p = fg_State(); }; }; m()(); L; l(_p->m_Items); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c11(CState *_p) { auto s = [&](auto &&self, int n) -> void { if (n) self(self, n - 1); _p = fg_State(); }; s(s, 2); L; l(_p->m_Items); } // W recursion
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c12(CState *_p) { auto s = [&](this auto &&self, int n) -> void { if (n) self(n - 1); _p = fg_State(); }; s(2); L; l(_p->m_Items); } // W recursion by this
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c13(CState *_p) { struct CD { decltype([] { }) m; }; auto s = [&] { _p = fg_State(); }; struct CG { decltype(s) &m_f; ~CG() { m_f(); } }; { CG g{s}; } L; l(_p->m_Items); } // W run by a guard
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c14(CState *_p) { auto s = [&] { _p = fg_State(); }; auto t = [&] { s(); }; t(); L; l(_p->m_Items); } // W by another
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c15(CState *_p) { auto s = [&] { _p = fg_State(); }; auto t = [&] { (void)sizeof(s); }; t(); L; l(_p->m_Items); } // W the closure is named in another: false
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c16(CState *_p) { auto s = [&] { _p = fg_State(); }; int n = (s(), 1); (void)n; L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c17(CState *_p) { auto s = [&] { _p = fg_State(); }; s.operator()(); L; l(_p->m_Items); } // W by name
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c18(CState *_p) { auto s = [&] { _p = fg_State(); return 1; }; int a[2] = {s(), 1}; (void)a; L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c19(CState *_p) { auto s = [&] { _p = fg_State(); }; try { throw s; } catch (decltype(s) &c) { c(); } L; l(_p->m_Items); } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c20(CState *_p) { auto s = [&](int n = 1) { _p = fg_State(); }; (g_b ? s : s)(); L; l(_p->m_Items); } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c21(CState *_p) { auto s = [&] { _p = fg_State(); }; auto p = &decltype(s)::operator(); (s.*p)(); L; l(_p->m_Items); } // W a member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x1(CState *_p) { L; auto s = [&] { _p = fg_State(); }; for (int i = 0; i < 2; ++i) { l(_p->m_Items); s(); } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x2(CState *_p) { L; auto s = [&] { _p = fg_State(); }; l(_p->m_Items); s(); } // C after (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH x3(CState *_p) { auto s = [&] { _p = fg_State(); }; mp_f = s; L; l(_p->m_Items); } // W? kept, another thread or call
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x4(CState *_p) { L; l(_p->m_Items); { struct CG { CState *&m_r; ~CG() { m_r = fg_State(); } } g{_p}; } l(_p->m_Items); } // W a guard
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x5(CState *_p) { struct CLc { CState *&m_r; void f() { m_r = fg_State(); } } s{_p}; s.f(); L; l(_p->m_Items); } // W a local class by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x6(CState *_p) { static CState **s_pp; s_pp = &_p; struct CLc { static void fs() { *s_pp = fg_State(); } }; CLc::fs(); L; l(_p->m_Items); } // W a local class by a static
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x7(CState *_p) { static CState *&s_r = _p; struct CLc { void f(CState *q = nullptr) { s_r = fg_State(); } }; CLc().f(); L; l(_p->m_Items); } // W a static reference
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH x9(PSh &_p) { _p = g_pSh; L; l(_p->m_Items); } // W a shared owner
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH xa(CState *const &_p) { const_cast<CState *&>(_p) = fg_State(); L; l(_p->m_Items); } // W a reference to a const pointer
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH xb(CState *const _p) { *const_cast<CState **>(&_p) = fg_State(); L; l(_p->m_Items); } // W a const pointer
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
