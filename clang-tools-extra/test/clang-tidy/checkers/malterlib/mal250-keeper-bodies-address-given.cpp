// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Members whose address is given away, and the others: each that can hold what the class is given has it, by its type. W: reported, C: clean.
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
struct V01 { CV *m_p; CV *m_q; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_p; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V01() { g_V = *m_p; } // W the member itself given away
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_p' can refer to what 'V01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:135: warning: 'm_p' can refer to what 'V01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V02 { CV *m_p; CV *m_q; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_q; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V02() { g_V = *m_p; } // W ANOTHER member given away: only by container of
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_q' can refer to what 'V02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:135: warning: 'm_p' can refer to what 'V02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V03 { CPair m_i; CV *m_q; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_i; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V03() { g_V = *m_i.m_a; } // W a struct member given away, a part read
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_i' can refer to what 'V03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:137: warning: 'm_i' can refer to what 'V03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V04 { CV *m_a[2]; CV *m_q; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_a[0]; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V04() { g_V = *m_a[1]; } // W an element given away, another read
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_a' can refer to what 'V04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:141: warning: 'm_a' can refer to what 'V04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V05 { CV *m_p; CV *m_q; CV m_Other; CV **f_Pp() { return &m_p; } void f_Reg() { g_Reg.m_pObj = f_Pp(); } void f_Set(KA CV &_r) { fg_Und(_r); } ~V05() { g_V = *m_p; } // W its address by an own accessor
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'm_p' can refer to what 'V05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V06 { CV *m_p; CV *m_q; CV m_Other; void f_Reg() { CV **p = &m_p; g_Reg.m_pObj = p; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V06() { g_V = *m_p; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' can refer to what 'V06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:147: warning: 'm_p' can refer to what 'V06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V07 { struct CLink { void *m_pN; } m_Link; CV *m_p; CV m_Other; void f_Reg() { g_Reg.m_pObj = &m_Link; } void f_Set(KA CV &_r) { fg_Und(_r); } ~V07() { g_V = *m_p; } // W an intrusive link given away: the list reaches the object by container of
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_Link' can refer to what 'V07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a pa{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:166: warning: 'm_p' can refer to what 'V07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V08 { CV *m_p; CV *m_q; CV m_Other; void f_Reg() { fg_Und2(g_V, m_n); } int m_n; void f_Set(KA CV &_r) { fg_Und(_r); } ~V08() { g_V = *m_p; } // W a number given away
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'm_p' can refer to what 'V08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V09 { CV *m_p; CV *m_q; CV m_Other; void f_Reg() { g_Reg.m_pObj = this; } void f_Set(KA CV &_r) { fg_UndC(_r); } ~V09() { g_V = *m_p; } // W known false, by the type: the object given away, the function to const
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'm_p' can refer to what 'V09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct V10 { CV *m_p; CV *m_q; CV m_Other; friend void fg_Any1(V10 *_p); void f_Reg() { fg_Any1(this); } void f_Set(KA CV &_r) { fg_Und(_r); } ~V10() { g_V = *m_p; } // W the object given to a function
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'm_p' can refer to what 'V10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: V10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'V10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
