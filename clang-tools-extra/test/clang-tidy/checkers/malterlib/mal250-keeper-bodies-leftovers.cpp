// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What becomes of a parameter that a class keeps is told by the type of the members alone. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; bool operator == (CV const &_o) const; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
void fg_UndC(CV const &_v); void fg_Und(CV &_v); int fg_NGB(DMibNotGivenBack CV const &_v); int fg_NGBm(DMibNotGivenBack CV &_v); template <typename T> struct TCRefW { T *m_p; TCRefW(T *_p) : m_p(_p) {} T &operator * () const { return *m_p; } T *operator -> () const { return m_p; } }; struct CPl { CV *m_p = nullptr; };
#define KA DMibKeepsArgument
#define USE(K) void K##_u() { CD L; CV C; K g(C); INS; }
#define USES(K) void K##_u() { CD L; CV C; K g; g.f_Set(C); INS; }
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
inline thread_local CV t_V; inline CV g_aV[2]; struct CGl { CV m_v; CV *m_p; CFo m_f; void f_Set(KA CV const &_v); static CV ms_v; static CV *ms_p; }; inline CGl g_Gl; inline CV *g_apV[2]; CGl &fg_Gl(); CV &fg_GV(); inline CV &g_rV = g_V; void fg_Swap(CV &, CV &); void fg_KeepV(KA CV const &_v); template <typename T> void fg_Assign(T &_o, T const &_v) { _o = _v; }
#define R(N) CV &m_r; N(KA CV &_r) : m_r(_r) {}
#define PT(N) CV *m_p; N(KA CV &_r) : m_p(&_r) {}
namespace std { template <typename T> T &&move(T &_v) { return static_cast<T &&>(_v); } template <typename I, typename Fn> Fn for_each(I _b, I _e, Fn _f) { for (; _b != _e; ++_b) _f(*_b); return _f; } template <typename Fn, typename ...A> decltype(auto) invoke(Fn &&_f, A &&..._a) { return static_cast<Fn &&>(_f)(static_cast<A &&>(_a)...); } } struct CPair { CV *m_a; int m_n; }; struct CReg { void *m_pObj; void f_Fill(CV *_p); }; inline CReg g_Reg; struct CLogR { void f_Log(CV const &_v); }; inline CLogR g_Lg; CV &fg_Last();
void fg_Two(CV &_a, CV const &_b); void fg_PP(CV *&_p, CV &_r); void fg_Und2(CV &_r, int &_n);
struct Q01 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { fg_Und(_r); } ~Q01() { g_V = *m_p; } // W known false, by the type: the function alone, no way to the object
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' can refer to what 'Q01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q02 { CV *m_p; CV m_Other; Q02() { g_Reg.m_pObj = this; } void f_Set(KA CV &_r) { fg_Und(_r); } ~Q02() { g_V = *m_p; } // W the object given away by its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_p' can refer to what 'Q02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q03 { CV *m_p; CV m_Other; void f_Reg() { g_Reg.m_pObj = this; } void f_Set(KA CV &_r) { fg_Und(_r); } ~Q03() { g_V = *m_p; } // W given away by another method
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'm_p' can refer to what 'Q03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q04 { CV *m_p; CV m_Other; struct CSelf { CSelf(Q04 *_p) { g_Reg.m_pObj = _p; } }; CSelf m_s{this}; void f_Set(KA CV &_r) { fg_Und(_r); } ~Q04() { g_V = *m_p; } // W given away by a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'm_p' can refer to what 'Q04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q05 { CV *m_p; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_p; } void f_Set(KA CV &_r) { fg_Und(_r); } ~Q05() { g_V = *m_p; } // W the address of the member given away
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_p' can refer to what 'Q05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:126: warning: 'm_p' can refer to what 'Q05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q06 { CV *m_p; CV m_Other; CV m_Own; void f_Set(KA CV &_r) { fg_Two(m_Own, _r); } ~Q06() { g_V = m_Own; } // W a member of it beside
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Own' can refer to what 'Q06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q07 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { fg_PP(m_p, _r); } ~Q07() { g_V = *m_p; } // W the member itself beside, by reference
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_p' can refer to what 'Q07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q08 { CV *m_p; CV m_Other; int m_n; void f_Set(KA CV &_r) { fg_Und2(_r, m_n); } ~Q08() { g_V = *m_p; } // W a number member beside, by reference (container of)
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_p' can refer to what 'Q08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q09 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV **pp = &m_p; fg_PP(*pp, _r); } ~Q09() { g_V = *m_p; } // W the member beside by a local name
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_p' can refer to what 'Q09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q10 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { g_Lg.f_Log(_r); } ~Q10() { g_V = *m_p; } // W known false, by the type: logged by a global
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_p' can refer to what 'Q10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q11 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto p = &m_p; g_Reg.m_pObj = p; fg_Und(_r); } ~Q11() { g_V = *m_p; } // W given away in the same body
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_p' can refer to what 'Q11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:122: warning: 'm_p' can refer to what 'Q11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q11 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q12 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto l = [this] { return this; }; g_Reg.m_pObj = l(); fg_Und(_r); } ~Q12() { g_V = *m_p; } // W given away by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'm_p' can refer to what 'Q12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: Q12 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q13b { Q13b() { g_Reg.m_pObj = this; } }; struct Q13 : Q13b { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_Und(_r); } ~Q13() { g_V = *m_p; } // W a base that registered itself
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'm_p' can refer to what 'Q13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: Q13 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q14 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_Und(_r); } friend void fg_Mk(Q14 &_q); ~Q14() { g_V = *m_p; } // W a friend that got it elsewhere: its maker's
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' can refer to what 'Q14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: Q14 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct Q15 { CV *m_p; CV m_Other; static Q15 *ms_p; void f_Set(KA CV &_r) { ms_p = this; fg_Und(_r); } ~Q15() { g_V = *m_p; } // W a static of itself
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_p' can refer to what 'Q15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: Q15 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct Q16b { Q16b(); virtual ~Q16b(); }; struct Q16 : Q16b { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_Und(_r); } ~Q16() { g_V = *m_p; } // W a base whose constructor isn't seen
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'm_p' can refer to what 'Q16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: Q16 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'Q16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R01 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto l = [&](CV *_x) { m_p = _x; }; l(&_r); } ~R01() { g_V = *m_p; } // W a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'm_p' can refer to what 'R01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R02 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto l = [&](auto &_x) { m_p = &_x; }; l(_r); } ~R02() { g_V = *m_p; } // W a generic closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: 'm_p' can refer to what 'R02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R03 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { std::invoke([&](CV &_x) { m_p = &_x; }, _r); } ~R03() { g_V = *m_p; } // W through invoke
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'm_p' can refer to what 'R03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R04 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { CV *a[1] = {&_r}; std::for_each(a, a + 1, [&](CV *_x) { m_p = _x; }); } ~R04() { g_V = *m_p; } // W through for_each
// CHECK-MESSAGES: :[[@LINE-1]]:179: warning: 'm_p' can refer to what 'R04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R05 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { try { throw &_r; } catch (CV *p) { m_p = p; } } ~R05() { g_V = *m_p; } // W an exception
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: 'm_p' can refer to what 'R05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R06 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { static CV *s_p; s_p = &_r; m_p = s_p; } ~R06() { g_V = *m_p; } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'm_p' can refer to what 'R06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R07 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { g_pV = &_r; m_p = g_pV; } ~R07() { g_V = *m_p; } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'm_p' can refer to what 'R07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R08 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { g_Reg.m_pObj = &_r; m_p = static_cast<CV *>(g_Reg.m_pObj); } ~R08() { g_V = *m_p; } // W a global's member
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: 'm_p' can refer to what 'R08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R09 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { fg_Und(_r); m_p = &fg_Last(); } ~R09() { g_V = *m_p; } // W what a function remembers
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'm_p' can refer to what 'R09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R10 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { asm volatile("" : "=r"(m_p) : "0"(&_r)); } ~R10() { g_V = *m_p; } // W inline assembly
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'm_p' can refer to what 'R10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R11 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto u = reinterpret_cast<__UINTPTR_TYPE__>(&_r); m_p = reinterpret_cast<CV *>(u); } ~R11() { g_V = *m_p; } // W an integer on the way
// CHECK-MESSAGES: :[[@LINE-1]]:192: warning: 'm_p' can refer to what 'R11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R11 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R12 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto u = reinterpret_cast<__UINTPTR_TYPE__>(&_r) + 1; m_p = reinterpret_cast<CV *>(u - 1); } ~R12() { g_V = *m_p; } // W arithmetic on it
// CHECK-MESSAGES: :[[@LINE-1]]:200: warning: 'm_p' can refer to what 'R12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R12 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R13 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { void *v = &_r; m_p = static_cast<CV *>(v); } ~R13() { g_V = *m_p; } // W a void pointer on the way
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: 'm_p' can refer to what 'R13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R13 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R14 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { m_p = nullptr; m_p += &_r - m_p; } ~R14() { g_V = *m_p; } // W pointer arithmetic
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'm_p' can refer to what 'R14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R14 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R15 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { union { CV *a; void *b; } u; u.a = &_r; m_p = static_cast<CV *>(u.b); } ~R15() { g_V = *m_p; } // W a local union
// CHECK-MESSAGES: :[[@LINE-1]]:179: warning: 'm_p' can refer to what 'R15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R15 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R16 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { CV *p; __builtin_memcpy(&p, &g_pV, 0); __atomic_store_n(&p, &_r, 0); m_p = __atomic_load_n(&p, 0); } ~R16() { g_V = *m_p; } // W atomic builtins
// CHECK-MESSAGES: :[[@LINE-1]]:208: warning: 'm_p' can refer to what 'R16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R16 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R17 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { __atomic_store_n(&m_p, &_r, 0); } ~R17() { g_V = *m_p; } // W an atomic store into the member
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'm_p' can refer to what 'R17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R17 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R18 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { CPair a[2] = {}; a[1].m_a = &_r; for (auto &[x, n] : a) if (x) m_p = x; } ~R18() { g_V = *m_p; } // W bindings of an array
// CHECK-MESSAGES: :[[@LINE-1]]:181: warning: 'm_p' can refer to what 'R18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R18 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R19 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto pp = new CV *(&_r); m_p = *pp; } ~R19() { g_V = *m_p; } // W the heap
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'm_p' can refer to what 'R19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R19 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R20 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { struct CLoc { CV *p; CV *operator () () { return p; } } c{&_r}; m_p = c(); } ~R20() { g_V = *m_p; } // W a local class's call operator
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:184: warning: 'm_p' can refer to what 'R20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R20 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R21 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { struct CLoc { CV *p; operator CV * () { return p; } } c{&_r}; m_p = c; } ~R21() { g_V = *m_p; } // W a local class's conversion
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:180: warning: 'm_p' can refer to what 'R21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R21 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R22 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { struct CLoc { CV **o; CV *p; ~CLoc() { *o = p; } } c{&m_p, &_r}; } ~R22() { g_V = *m_p; } // W a local class's destructor
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'm_p' can refer to what 'R22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R22 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R23 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto f = [p = &_r]() -> CV * { return p; }; m_p = f(); } ~R23() { g_V = *m_p; } // W a closure that gives its capture
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'm_p' can refer to what 'R23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R23 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R24 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { auto f = +[](R24 *s, CV *x) { s->m_p = x; }; f(this, &_r); } ~R24() { g_V = *m_p; } // W a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: 'm_p' can refer to what 'R24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R24 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R25 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { void (R25::*pf)(CV &) = &R25::f_In; (this->*pf)(_r); } ~R25() { g_V = *m_p; } // W a pointer to member function
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'm_p' can refer to what 'R25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R25 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct R26 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { f_In(_r); } ~R26() { g_V = *m_p; } // W a helper
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_p' can refer to what 'R26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R26 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R27 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { switch (g_n) { case 0: m_p = &_r; } } ~R27() { g_V = *m_p; } // W a switch
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'm_p' can refer to what 'R27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R27 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct R28 { CV *m_p; CV m_Other; void f_In(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { m_p = &_r == nullptr ? nullptr : &_r; } ~R28() { g_V = *m_p; } // W nested conditionals
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'm_p' can refer to what 'R28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } };  // W known false, by the type: R28 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'R28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct U01 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (&_r == g_pV) return; g_n = _r.m_n; (void)_r; _r.f_Run(); g_b = _r == g_V; } ~U01() { g_V = m_Other; } }; // W known false, by the type: only read, compared, run
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'm_Other' can refer to what 'U01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct U02 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { m_p = &_r; g_Lg.f_Log(_r); fg_UndC(_r); fg_NGB(_r); } ~U02() { g_V = m_Other; } }; // W known false, by the type: followed, and logged
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'm_Other' can refer to what 'U02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct U03 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV c = _r; c.f_Run(); m_p = &_r; } ~U03() { g_V = m_Other; } }; // W known false, by the type: a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_Other' can refer to what 'U03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
