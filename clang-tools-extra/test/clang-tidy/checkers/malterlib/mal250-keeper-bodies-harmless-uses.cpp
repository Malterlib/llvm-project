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
struct W01 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (&_r == g_pV) return; } ~W01() { g_V = m_Other; } }; // C if (&_r == g_pV) return;
struct W02 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_n = _r.m_n; } ~W02() { g_V = m_Other; } }; // C g_n = _r.m_n;
struct W03 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { (void)_r; } ~W03() { g_V = m_Other; } }; // C (void)_r;
struct W04 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Run(); } ~W04() { g_V = m_Other; } }; // C _r.f_Run();
struct W05 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = _r == g_V; } ~W05() { g_V = m_Other; } }; // C g_b = _r == g_V;
struct W06 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (_r.m_n > 2) ++g_n; } ~W06() { g_V = m_Other; } }; // C if (_r.m_n > 2) ++g_n;
struct W07 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Get()(); } ~W07() { g_V = m_Other; } }; // C _r.f_Get()();
struct W08 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { for (int i = 0; i < _r.m_n; ++i) ++g_n; } ~W08() { g_V = m_Other; } }; // C for (int i = 0; i < _r.m_n; ++i) ++g_n;
struct W09 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV c = _r; c.f_Run(); } ~W09() { g_V = m_Other; } }; // C CV c = _r; c.f_Run();
struct W10 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_V.f_Run(); _r.m_n = 3; } ~W10() { g_V = m_Other; } }; // C g_V.f_Run(); _r.m_n = 3;
struct W11 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r = CV(); } ~W11() { g_V = m_Other; } }; // C _r = CV();
struct W12 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_NGBm(_r); } ~W12() { g_V = m_Other; } }; // C fg_NGBm(_r);
struct W13 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = fg_NGB(_r) > 1; } ~W13() { g_V = m_Other; } }; // C g_b = fg_NGB(_r) > 1;
struct W14 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { auto l = [&] { _r.f_Run(); }; l(); } ~W14() { g_V = m_Other; } }; // C auto l = [&] { _r.f_Run(); }; l();
struct W15 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV *p = &_r; p->f_Run(); } ~W15() { g_V = m_Other; } }; // C CV *p = &_r; p->f_Run();
struct W16 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_Insert(CFo()); } ~W16() { g_V = m_Other; } }; // C _r.f_Insert(CFo());
struct W17 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { _r.f_ForEach([](CFo &f) { f(); }); } ~W17() { g_V = m_Other; } }; // C _r.f_ForEach([](CFo &f) { f(); });
struct W18 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { m_p = &_r; if (m_p == &_r) ++g_n; } ~W18() { g_V = m_Other; } }; // C m_p = &_r; if (m_p == &_r) ++g_n;
struct W19 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV *p = &_r; if (!p || g_b) return; m_p = p; } ~W19() { g_V = m_Other; } }; // C tested by a pointer
struct W20 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { switch (_r.m_n) { default: break; } } ~W20() { g_V = m_Other; } }; // C switch (_r.m_n) { default: break; }
struct W21 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { return (void)(g_n = _r.m_n); } ~W21() { g_V = m_Other; } }; // C return (void)(g_n = _r.m_n);
struct W22 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV const &c = _r; g_n = c.m_n; } ~W22() { g_V = m_Other; } }; // C CV const &c = _r; g_n = c.m_n;
struct W23 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { (void)sizeof(_r); } ~W23() { g_V = m_Other; } }; // C (void)sizeof(_r);
struct W24 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { fg_InP([&] { _r.f_Run(); }); } ~W24() { g_V = m_Other; } }; // C fg_InP([&] { _r.f_Run(); });
struct W25 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { m_p = &_r; g_Lg.f_Log(*m_p); } ~W25() { g_V = m_Other; } }; // C m_p = &_r; g_Lg.f_Log(*m_p);
struct W26 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { static_assert(sizeof(_r) > 0); } ~W26() { g_V = m_Other; } }; // C static_assert(sizeof(_r) > 0);
struct W27 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CFo f = _r.m_f; f(); } ~W27() { g_V = m_Other; } }; // C CFo f = _r.m_f; f();
struct W28 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { g_b = _r.m_n == g_V.m_n; } ~W28() { g_V = m_Other; } }; // C g_b = _r.m_n == g_V.m_n;
struct W29 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (_r == g_V) ++g_n; } ~W29() { g_V = m_Other; } }; // C compared with a global in a condition
struct W30 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { if (g_V == _r) ++g_n; } ~W30() { g_V = m_Other; } }; // C the global on the left
struct W31 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { CV c; g_b = _r == c; } ~W31() { g_V = m_Other; } }; // C with a local
struct W32 { CV *m_p; CV m_Other; void f_Set(KA CV &_r) { bool b = _r == g_V; (void)b; } ~W32() { g_V = m_Other; } }; // C into a local
