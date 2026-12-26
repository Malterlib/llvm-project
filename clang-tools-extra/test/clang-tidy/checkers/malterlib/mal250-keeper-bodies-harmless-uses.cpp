// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Harmless uses of what a class keeps don't lose it. W: reported, C: clean.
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
template <typename Fn> void fg_InP(DMibRunsGivenFunctionInPlace Fn const &_f) { _f(); }
#define INP
struct W01 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (&_r == g_pV) return; } ~W01() { g_V = m_Other; } }; // W known false, by the type: if (&_r == g_pV) return;
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Other' can refer to what 'W01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W02 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_n = _r.m_n; } ~W02() { g_V = m_Other; } }; // W known false, by the type: g_n = _r.m_n;
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Other' can refer to what 'W02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W03 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { (void)_r; } ~W03() { g_V = m_Other; } }; // W known false, by the type: (void)_r;
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_Other' can refer to what 'W03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W04 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Run(); } ~W04() { g_V = m_Other; } }; // W known false, by the type: _r.f_Run();
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Other' can refer to what 'W04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W05 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = _r == g_V; } ~W05() { g_V = m_Other; } }; // W known false, by the type: g_b = _r == g_V;
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_Other' can refer to what 'W05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W06 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (_r.m_n > 2) ++g_n; } ~W06() { g_V = m_Other; } }; // W known false, by the type: if (_r.m_n > 2) ++g_n;
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_Other' can refer to what 'W06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W07 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Get()(); } ~W07() { g_V = m_Other; } }; // W known false, by the type: _r.f_Get()();
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Other' can refer to what 'W07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W08 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { for (int i = 0; i < _r.m_n; ++i) ++g_n; } ~W08() { g_V = m_Other; } }; // W known false, by the type: for (int i = 0; i < _r.m_n; ++i) ++g_n;
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_Other' can refer to what 'W08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W09 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV c = _r; c.f_Run(); } ~W09() { g_V = m_Other; } }; // W known false, by the type: CV c = _r; c.f_Run();
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Other' can refer to what 'W09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W10 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_V.f_Run(); _r.m_n = 3; } ~W10() { g_V = m_Other; } }; // W known false, by the type: g_V.f_Run(); _r.m_n = 3;
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Other' can refer to what 'W10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W11 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r = CV(); } ~W11() { g_V = m_Other; } }; // W known false, by the type: _r = CV();
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_Other' can refer to what 'W11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W12 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_NGBm(_r); } ~W12() { g_V = m_Other; } }; // W known false, by the type: fg_NGBm(_r);
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_Other' can refer to what 'W12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W13 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = fg_NGB(_r) > 1; } ~W13() { g_V = m_Other; } }; // W known false, by the type: g_b = fg_NGB(_r) > 1;
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Other' can refer to what 'W13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W14 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { auto l = [&] { _r.f_Run(); }; l(); } ~W14() { g_V = m_Other; } }; // W known false, by the type: auto l = [&] { _r.f_Run(); }; l();
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'm_Other' can refer to what 'W14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W15 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV *p = &_r; p->f_Run(); } ~W15() { g_V = m_Other; } }; // W known false, by the type: CV *p = &_r; p->f_Run();
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Other' can refer to what 'W15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W16 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Insert(CFo()); } ~W16() { g_V = m_Other; } }; // W known false, by the type: _r.f_Insert(CFo());
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_Other' can refer to what 'W16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W17 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_ForEach([](CFo &f) { f(); }); } ~W17() { g_V = m_Other; } }; // W known false, by the type: _r.f_ForEach([](CFo &f) { f(); });
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'm_Other' can refer to what 'W17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W18 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { m_p = &_r; if (m_p == &_r) ++g_n; } ~W18() { g_V = m_Other; } }; // W known false, by the type: m_p = &_r; if (m_p == &_r) ++g_n;
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'm_Other' can refer to what 'W18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W19 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV *p = &_r; if (!p || g_b) return; m_p = p; } ~W19() { g_V = m_Other; } }; // W known false, by the type: tested by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_Other' can refer to what 'W19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W20 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { switch (_r.m_n) { default: break; } } ~W20() { g_V = m_Other; } }; // W known false, by the type: switch (_r.m_n) { default: break; }
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'm_Other' can refer to what 'W20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W21 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { return (void)(g_n = _r.m_n); } ~W21() { g_V = m_Other; } }; // W known false, by the type: return (void)(g_n = _r.m_n);
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Other' can refer to what 'W21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W22 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV const &c = _r; g_n = c.m_n; } ~W22() { g_V = m_Other; } }; // W known false, by the type: CV const &c = _r; g_n = c.m_n;
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_Other' can refer to what 'W22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W23 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { (void)sizeof(_r); } ~W23() { g_V = m_Other; } }; // W known false, by the type: (void)sizeof(_r);
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'm_Other' can refer to what 'W23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W24 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_InP([&] { _r.f_Run(); }); } ~W24() { g_V = m_Other; } }; // W known false, by the type: fg_InP([&] { _r.f_Run(); });
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Other' can refer to what 'W24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W25 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { m_p = &_r; g_Lg.f_Log(*m_p); } ~W25() { g_V = m_Other; } }; // W known false, by the type: m_p = &_r; g_Lg.f_Log(*m_p);
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Other' can refer to what 'W25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W26 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { static_assert(sizeof(_r) > 0); } ~W26() { g_V = m_Other; } }; // W known false, by the type: static_assert(sizeof(_r) > 0);
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_Other' can refer to what 'W26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W27 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CFo f = _r.m_f; f(); } ~W27() { g_V = m_Other; } }; // W known false, by the type: CFo f = _r.m_f; f();
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_Other' can refer to what 'W27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W28 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = _r.m_n == g_V.m_n; } ~W28() { g_V = m_Other; } }; // W known false, by the type: g_b = _r.m_n == g_V.m_n;
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Other' can refer to what 'W28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W29 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (_r == g_V) ++g_n; } ~W29() { g_V = m_Other; } }; // W known false, by the type: compared with a global in a condition
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Other' can refer to what 'W29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W30 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (g_V == _r) ++g_n; } ~W30() { g_V = m_Other; } }; // W known false, by the type: the global on the left
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Other' can refer to what 'W30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W31 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV c; g_b = _r == c; } ~W31() { g_V = m_Other; } }; // W known false, by the type: with a local
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_Other' can refer to what 'W31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct W32 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { bool b = _r == g_V; (void)b; } ~W32() { g_V = m_Other; } }; // W known false, by the type: into a local
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Other' can refer to what 'W32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
