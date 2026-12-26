// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The ways of what a class is given to keep to a member: counted by its type, the other member too (mal250-keeper-bodies-ways-named has the same with the member named). W: reported, C: clean.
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
namespace std { template <typename T> T &&move(T &_v) { return static_cast<T &&>(_v); } template <typename T> T *addressof(T &_v) { return __builtin_addressof(_v); } template <typename T> struct unique_ptr { T *m_p; unique_ptr(); explicit unique_ptr(T *_p); void reset(T *_p); T &operator * () const; T *get() const; }; } void *operator new(__SIZE_TYPE__, void *_p) noexcept; struct CHoldP { CV *m_p; CHoldP(); CHoldP(CV *_p) : m_p(_p) {} void f_Set(CV *_p) { m_p = _p; } }; struct CHoldU { CV *m_p; CHoldU(); CHoldU(CV *_p); void f_Set(CV *_p); }; struct CPair { CV *m_a; int m_n; }; CPair fg_Pair(CV &_v); CV *fg_IdU(CV *_p); CV *fg_IdP(DMibReturnsPart() CV *_p); void fg_Out(CV **_pp, CV *_p); template <typename T> struct TCVecM { TCVecM(); void f_Add(T const &_v); void f_AddK(KA T const &_v); T &operator [] (int _i); T *begin(); };
void fg_SwapP(CV *&_a, CV *&_b);
struct B01 { CV *m_p; CV m_Other;  B01(KA CV &_r) { m_p = &_r; } ~B01() { g_V = *m_p; } // W directly
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_p' can refer to what 'B01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T01 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = &_r; } ~T01() { g_V = *m_p; } // W directly
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_p' can refer to what 'T01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B02 { CV *m_p; CV m_Other;  B02(KA CV &_r) { CV *p = &_r; m_p = p; } ~B02() { g_V = *m_p; } // W a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' can refer to what 'B02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T02 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *p = &_r; m_p = p; } ~T02() { g_V = *m_p; } // W a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_p' can refer to what 'T02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B03 { CV *m_p; CV m_Other;  B03(KA CV &_r) { CV *p; p = &_r; m_p = p; } ~B03() { g_V = *m_p; } // W a local pointer assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_p' can refer to what 'B03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T03 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *p; p = &_r; m_p = p; } ~T03() { g_V = *m_p; } // W a local pointer assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_p' can refer to what 'T03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B04 { CV *m_p; CV m_Other;  B04(KA CV &_r) { CV &r = _r; m_p = &r; } ~B04() { g_V = *m_p; } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' can refer to what 'B04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T04 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV &r = _r; m_p = &r; } ~T04() { g_V = *m_p; } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_p' can refer to what 'T04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B05 { CV *m_p; CV m_Other;  B05(KA CV &_r) { m_p = g_b ? &_r : nullptr; } ~B05() { g_V = *m_p; } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_p' can refer to what 'B05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T05 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = g_b ? &_r : nullptr; } ~T05() { g_V = *m_p; } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_p' can refer to what 'T05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B06 { CV *m_p; CV m_Other;  B06(KA CV &_r) { if (CV *p = &_r) m_p = p; } ~B06() { g_V = *m_p; } // W a condition variable
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_p' can refer to what 'B06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T06 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { if (CV *p = &_r) m_p = p; } ~T06() { g_V = *m_p; } // W a condition variable
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_p' can refer to what 'T06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B07 { CV *m_p; CV m_Other; void f_Help(CV &_x) { m_p = &_x; } B07(KA CV &_r) { f_Help(_r); } ~B07() { g_V = *m_p; } // W a helper method given it
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' can refer to what 'B07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T07 { CV *m_p; CV m_Other; void f_Help(CV &_x) { m_p = &_x; } void f_Set(KA CV &_r) { f_Help(_r); } ~T07() { g_V = *m_p; } // W a helper method given it
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'm_p' can refer to what 'T07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B08 { CV *m_p; CV m_Other; static void f_Help(CV *_x, B08 *_s) { _s->m_p = _x; } B08(KA CV &_r) { f_Help(&_r, this); } ~B08() { g_V = *m_p; } // W a static helper given it and this
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'm_p' can refer to what 'B08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T08 { CV *m_p; CV m_Other; static void f_Help(CV *_x, T08 *_s) { _s->m_p = _x; } void f_Set(KA CV &_r) { f_Help(&_r, this); } ~T08() { g_V = *m_p; } // W a static helper given it and this
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: 'm_p' can refer to what 'T08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B09 { CV *m_p; CV m_Other; void f_HelpU(CV &_x); B09(KA CV &_r) { f_HelpU(_r); } ~B09() { g_V = *m_p; } // W a helper without a body
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_p' can refer to what 'B09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T09 { CV *m_p; CV m_Other; void f_HelpU(CV &_x); void f_Set(KA CV &_r) { f_HelpU(_r); } ~T09() { g_V = *m_p; } // W a helper without a body
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'm_p' can refer to what 'T09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B10 { CV *m_p; CV m_Other;  B10(KA CV &_r) { [&] { m_p = &_r; }(); } ~B10() { g_V = *m_p; } // W a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' can refer to what 'B10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T10 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { [&] { m_p = &_r; }(); } ~T10() { g_V = *m_p; } // W a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_p' can refer to what 'T10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B11 { CV *m_p; CV m_Other;  B11(KA CV &_r) { auto l = [&](CV *_x) { m_p = _x; }; l(&_r); } ~B11() { g_V = *m_p; } // W a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'm_p' can refer to what 'B11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B11 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T11 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto l = [&](CV *_x) { m_p = _x; }; l(&_r); } ~T11() { g_V = *m_p; } // W a closure's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_p' can refer to what 'T11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T11 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B12 { CV *m_p; CV m_Other;  B12(KA CV &_r) { auto l = [this, p = &_r] { m_p = p; }; l(); } ~B12() { g_V = *m_p; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'm_p' can refer to what 'B12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B12 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T12 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto l = [this, p = &_r] { m_p = p; }; l(); } ~T12() { g_V = *m_p; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_p' can refer to what 'T12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T12 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B13 { CHoldP m_h; CV m_Other;  B13(KA CV &_r) { m_h = CHoldP(&_r); } ~B13() { g_V = *m_h.m_p; } // W a member's class, constructed
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_h' can refer to what 'B13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B13 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T13 { CHoldP m_h; CV m_Other;  void f_Set(KA CV &_r) { m_h = CHoldP(&_r); } ~T13() { g_V = *m_h.m_p; } // W a member's class, constructed
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_h' can refer to what 'T13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T13 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B14 { CHoldP m_h; CV m_Other;  B14(KA CV &_r) { m_h.f_Set(&_r); } ~B14() { g_V = *m_h.m_p; } // W a member's setter
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_h' can refer to what 'B14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B14 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T14 { CHoldP m_h; CV m_Other;  void f_Set(KA CV &_r) { m_h.f_Set(&_r); } ~T14() { g_V = *m_h.m_p; } // W a member's setter
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_h' can refer to what 'T14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T14 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B15 { CHoldU m_h; CV m_Other;  B15(KA CV &_r) { m_h.f_Set(&_r); } ~B15() { g_V = *m_h.m_p; } // W a member's setter without a body
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_h' can refer to what 'B15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B15 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T15 { CHoldU m_h; CV m_Other;  void f_Set(KA CV &_r) { m_h.f_Set(&_r); } ~T15() { g_V = *m_h.m_p; } // W a member's setter without a body
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_h' can refer to what 'T15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T15 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B16 { CPl m_i; CV m_Other;  B16(KA CV &_r) { m_i.m_p = &_r; } ~B16() { g_V = *m_i.m_p; } // W a member of a member
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_i' can refer to what 'B16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B16 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T16 { CPl m_i; CV m_Other;  void f_Set(KA CV &_r) { m_i.m_p = &_r; } ~T16() { g_V = *m_i.m_p; } // W a member of a member
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_i' can refer to what 'T16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T16 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B17 { CPl m_i; CV m_Other;  B17(KA CV &_r) { m_i = CPl{&_r}; } ~B17() { g_V = *m_i.m_p; } // W a braced aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_i' can refer to what 'B17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B17 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T17 { CPl m_i; CV m_Other;  void f_Set(KA CV &_r) { m_i = CPl{&_r}; } ~T17() { g_V = *m_i.m_p; } // W a braced aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_i' can refer to what 'T17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T17 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B18 { CPl m_i; CV m_Other;  B18(KA CV &_r) { CPl i{&_r}; m_i = i; } ~B18() { g_V = *m_i.m_p; } // W a local aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_i' can refer to what 'B18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B18 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T18 { CPl m_i; CV m_Other;  void f_Set(KA CV &_r) { CPl i{&_r}; m_i = i; } ~T18() { g_V = *m_i.m_p; } // W a local aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_i' can refer to what 'T18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T18 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B19 { CPl m_i; CV m_Other;  B19(KA CV &_r) { CPl i; i.m_p = &_r; m_i = i; } ~B19() { g_V = *m_i.m_p; } // W a local aggregate filled
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_i' can refer to what 'B19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B19 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T19 { CPl m_i; CV m_Other;  void f_Set(KA CV &_r) { CPl i; i.m_p = &_r; m_i = i; } ~T19() { g_V = *m_i.m_p; } // W a local aggregate filled
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_i' can refer to what 'T19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T19 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B20 { CV *m_a[2]; CV m_Other;  B20(KA CV &_r) { m_a[1] = &_r; } ~B20() { g_V = *m_a[1]; } // W an array element
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_a' can refer to what 'B20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B20 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T20 { CV *m_a[2]; CV m_Other;  void f_Set(KA CV &_r) { m_a[1] = &_r; } ~T20() { g_V = *m_a[1]; } // W an array element
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'm_a' can refer to what 'T20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T20 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B21 { CV *m_a[2]; CV m_Other;  B21(KA CV &_r) { for (auto &p : m_a) p = &_r; } ~B21() { g_V = *m_a[0]; } // W a range for
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_a' can refer to what 'B21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B21 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T21 { CV *m_a[2]; CV m_Other;  void f_Set(KA CV &_r) { for (auto &p : m_a) p = &_r; } ~T21() { g_V = *m_a[0]; } // W a range for
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_a' can refer to what 'T21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T21 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B22 { CV *m_p; CV m_Other;  B22(KA CV &_r) { auto [a, n] = CPair{&_r, 1}; m_p = a; } ~B22() { g_V = *m_p; } // W a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_p' can refer to what 'B22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B22 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T22 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto [a, n] = CPair{&_r, 1}; m_p = a; } ~T22() { g_V = *m_p; } // W a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_p' can refer to what 'T22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T22 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B23 { CV *m_p; CV m_Other; CPair m_o; B23(KA CV &_r) { auto &[a, n] = m_o; a = &_r; m_p = m_o.m_a; } ~B23() { g_V = *m_p; } // W a binding of a member
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'm_p' can refer to what 'B23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B23 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T23 { CV *m_p; CV m_Other; CPair m_o; void f_Set(KA CV &_r) { auto &[a, n] = m_o; a = &_r; m_p = m_o.m_a; } ~T23() { g_V = *m_p; } // W a binding of a member
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'm_p' can refer to what 'T23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T23 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B24 { union { CV *m_p; int m_u; }; CV m_Other;  B24(KA CV &_r) { m_p = &_r; } ~B24() { g_V = *m_p; } // W an anonymous union
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' can refer to what 'B24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B24 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T24 { union { CV *m_p; int m_u; }; CV m_Other;  void f_Set(KA CV &_r) { m_p = &_r; } ~T24() { g_V = *m_p; } // W an anonymous union
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_p' can refer to what 'T24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T24 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B25 { union { CV *m_q; void *m_v; }; CV m_Other;  B25(KA CV &_r) { m_q = &_r; } ~B25() { g_V = *static_cast<CV *>(m_v); } // W read by the other union member
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_v' can refer to what 'B25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B25 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T25 { union { CV *m_q; void *m_v; }; CV m_Other;  void f_Set(KA CV &_r) { m_q = &_r; } ~T25() { g_V = *static_cast<CV *>(m_v); } // W read by the other union member
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'm_v' can refer to what 'T25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T25 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B26 { CV *m_p; CV m_Other;  B26(KA CV &_r) { m_p = std::addressof(_r); } ~B26() { g_V = *m_p; } // W std::addressof
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_p' can refer to what 'B26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B26 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T26 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = std::addressof(_r); } ~T26() { g_V = *m_p; } // W std::addressof
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_p' can refer to what 'T26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T26 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B27 { CV *m_p; CV m_Other;  B27(KA CV &_r) { m_p = fg_IdP(&_r); } ~B27() { g_V = *m_p; } // W a declared part
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' can refer to what 'B27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B27 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T27 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = fg_IdP(&_r); } ~T27() { g_V = *m_p; } // W a declared part
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_p' can refer to what 'T27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T27 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B28 { CV *m_p; CV m_Other;  B28(KA CV &_r) { m_p = fg_IdU(&_r); } ~B28() { g_V = *m_p; } // W an undeclared function's result
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' can refer to what 'B28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B28 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T28 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = fg_IdU(&_r); } ~T28() { g_V = *m_p; } // W an undeclared function's result
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_p' can refer to what 'T28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T28 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B29 { CV *m_p; CV m_Other;  B29(KA CV &_r) { fg_Out(&m_p, &_r); } ~B29() { g_V = *m_p; } // W an undeclared function given both
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' can refer to what 'B29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B29 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T29 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { fg_Out(&m_p, &_r); } ~T29() { g_V = *m_p; } // W an undeclared function given both
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_p' can refer to what 'T29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T29 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B30 { CV *m_p; CV m_Other;  B30(KA CV &_r) { CV **pp = &m_p; *pp = &_r; } ~B30() { g_V = *m_p; } // W a pointer to the member
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_p' can refer to what 'B30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B30 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T30 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV **pp = &m_p; *pp = &_r; } ~T30() { g_V = *m_p; } // W a pointer to the member
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_p' can refer to what 'T30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T30 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B31 { CV *m_p; CV m_Other;  B31(KA CV &_r) { CV *&r = m_p; r = &_r; } ~B31() { g_V = *m_p; } // W a reference to the member
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_p' can refer to what 'B31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B31 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T31 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *&r = m_p; r = &_r; } ~T31() { g_V = *m_p; } // W a reference to the member
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'm_p' can refer to what 'T31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T31 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B32 { CV *m_p; CV m_Other;  B32(KA CV &_r) { auto pm = &B32::m_p; this->*pm = &_r; } ~B32() { g_V = *m_p; } // W a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_p' can refer to what 'B32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B32 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T32 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { auto pm = &T32::m_p; this->*pm = &_r; } ~T32() { g_V = *m_p; } // W a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_p' can refer to what 'T32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T32 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B33 { void *m_v; CV m_Other;  B33(KA CV &_r) { m_v = &_r; } ~B33() { g_V = *static_cast<CV *>(m_v); } // W a void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_v' can refer to what 'B33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B33 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T33 { void *m_v; CV m_Other;  void f_Set(KA CV &_r) { m_v = &_r; } ~T33() { g_V = *static_cast<CV *>(m_v); } // W a void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_v' can refer to what 'T33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T33 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B34 { __UINTPTR_TYPE__ m_u; CV m_Other;  B34(KA CV &_r) { m_u = reinterpret_cast<__UINTPTR_TYPE__>(&_r); } ~B34() { g_V = *reinterpret_cast<CV *>(m_u); } // C known limit (a defect), silent: an integer
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B34 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B34' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T34 { __UINTPTR_TYPE__ m_u; CV m_Other;  void f_Set(KA CV &_r) { m_u = reinterpret_cast<__UINTPTR_TYPE__>(&_r); } ~T34() { g_V = *reinterpret_cast<CV *>(m_u); } // C known limit (a defect), silent: an integer
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T34 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T34' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B35 { CV *m_p; CV m_Other;  B35(KA CV &_r) { CV *_q = &_r; __builtin_memcpy(&m_p, &_q, sizeof(m_p)); } ~B35() { g_V = *m_p; } // W bytes of a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'm_p' can refer to what 'B35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B35 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T35 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *_q = &_r; __builtin_memcpy(&m_p, &_q, sizeof(m_p)); } ~T35() { g_V = *m_p; } // W bytes of a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'm_p' can refer to what 'T35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T35 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B36 { std::unique_ptr<CV> m_u; CV m_Other;  B36(KA CV &_r) { m_u.reset(&_r); } ~B36() { g_V = *m_u; } // W a wrapper's member function
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_u' can refer to what 'B36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B36 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T36 { std::unique_ptr<CV> m_u; CV m_Other;  void f_Set(KA CV &_r) { m_u.reset(&_r); } ~T36() { g_V = *m_u; } // W a wrapper's member function
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_u' can refer to what 'T36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T36 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B37 { TCVecM<CV *> m_l; CV m_Other;  B37(KA CV &_r) { m_l.f_Add(&_r); } ~B37() { g_V = *m_l[0]; } // W a container, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_l' can refer to what 'B37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B37 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T37 { TCVecM<CV *> m_l; CV m_Other;  void f_Set(KA CV &_r) { m_l.f_Add(&_r); } ~T37() { g_V = *m_l[0]; } // W a container, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_l' can refer to what 'T37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T37 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B38 { TCVecM<CV *> m_l; CV m_Other;  B38(KA CV &_r) { m_l.f_AddK(&_r); } ~B38() { g_V = *m_l[0]; } // W a container, declared
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_l' can refer to what 'B38' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B38 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B38' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T38 { TCVecM<CV *> m_l; CV m_Other;  void f_Set(KA CV &_r) { m_l.f_AddK(&_r); } ~T38() { g_V = *m_l[0]; } // W a container, declared
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_l' can refer to what 'T38' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T38 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T38' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B39 { CV *m_p; CV m_Other; CV *&f_Get() { return m_p; } B39(KA CV &_r) { f_Get() = &_r; } ~B39() { g_V = *m_p; } // W its own accessor
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'm_p' can refer to what 'B39' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B39 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B39' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T39 { CV *m_p; CV m_Other; CV *&f_Get() { return m_p; } void f_Set(KA CV &_r) { f_Get() = &_r; } ~T39() { g_V = *m_p; } // W its own accessor
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_p' can refer to what 'T39' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T39 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T39' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B40 { CV *m_p; CV m_Other;  B40(KA CV &_r) { new (&m_p) (CV *)(&_r); } ~B40() { g_V = *m_p; } // W placement new
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'm_p' can refer to what 'B40' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B40 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B40' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T40 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { new (&m_p) (CV *)(&_r); } ~T40() { g_V = *m_p; } // W placement new
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' can refer to what 'T40' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T40 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T40' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B41 { CV *m_p; CV m_Other;  B41(KA CV &_r) { m_p = (g_n++, &_r); } ~B41() { g_V = *m_p; } // W a comma
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_p' can refer to what 'B41' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B41 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B41' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T41 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = (g_n++, &_r); } ~T41() { g_V = *m_p; } // W a comma
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_p' can refer to what 'T41' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T41 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T41' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B42 { CV *m_p; CV m_Other;  B42(KA CV &_r) { m_p = ({ CV *p = &_r; p; }); } ~B42() { g_V = *m_p; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_p' can refer to what 'B42' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B42 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B42' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T42 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { m_p = ({ CV *p = &_r; p; }); } ~T42() { g_V = *m_p; } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_p' can refer to what 'T42' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T42 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T42' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B43 { CV *m_p; CV m_Other;  B43(KA CV &_r) { CV *p = nullptr; for (int i = 0; i < 2; ++i) { m_p = p; p = &_r; } } ~B43() { g_V = *m_p; } // W a loop
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'm_p' can refer to what 'B43' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B43 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B43' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T43 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *p = nullptr; for (int i = 0; i < 2; ++i) { m_p = p; p = &_r; } } ~T43() { g_V = *m_p; } // W a loop
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'm_p' can refer to what 'T43' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T43 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T43' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B44 { CV *m_p, *m_q; CV m_Other;  B44(KA CV &_r) { m_q = &_r; m_p = m_q; } ~B44() { g_V = *m_p; } // W from member to member
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_p' can refer to what 'B44' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B44 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B44' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T44 { CV *m_p, *m_q; CV m_Other;  void f_Set(KA CV &_r) { m_q = &_r; m_p = m_q; } ~T44() { g_V = *m_p; } // W from member to member
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_p' can refer to what 'T44' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T44 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T44' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B45 { CV *m_p, *m_q; CV m_Other; void f_Move() { m_p = m_q; } B45(KA CV &_r) { m_q = &_r; } ~B45() { g_V = *m_p; } // W from member to member in another method
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_p' can refer to what 'B45' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B45 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B45' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T45 { CV *m_p, *m_q; CV m_Other; void f_Move() { m_p = m_q; } void f_Set(KA CV &_r) { m_q = &_r; } ~T45() { g_V = *m_p; } // W from member to member in another method
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'm_p' can refer to what 'T45' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T45 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T45' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B46 { CFo *m_f; CV m_Other;  B46(KA CV &_r) { m_f = &_r.m_f; } ~B46() { g_f = *m_f; } // W a part's address
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_f' can refer to what 'B46' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B46 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B46' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T46 { CFo *m_f; CV m_Other;  void f_Set(KA CV &_r) { m_f = &_r.m_f; } ~T46() { g_f = *m_f; } // W a part's address
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_f' can refer to what 'T46' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T46 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T46' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B47 { CFo *m_f; CV m_Other;  B47(KA CV &_r) { m_f = &_r.f_Get(); } ~B47() { g_f = *m_f; } // W a getter's result
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_f' can refer to what 'B47' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B47 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B47' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T47 { CFo *m_f; CV m_Other;  void f_Set(KA CV &_r) { m_f = &_r.f_Get(); } ~T47() { g_f = *m_f; } // W a getter's result
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_f' can refer to what 'T47' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T47 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T47' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B48 { CFo *m_f; CV m_Other;  B48(KA CV &_r) { m_f = _r.f_Ptr(); } ~B48() { g_f = *m_f; } // W a getter's pointer
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_f' can refer to what 'B48' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B48 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B48' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T48 { CFo *m_f; CV m_Other;  void f_Set(KA CV &_r) { m_f = _r.f_Ptr(); } ~T48() { g_f = *m_f; } // W a getter's pointer
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_f' can refer to what 'T48' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T48 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T48' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B49 { CV m_c; CV m_Other;  B49(KA CV &_r) { m_c = _r; } ~B49() { g_V = m_c; } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_c' can refer to what 'B49' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B49 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B49' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T49 { CV m_c; CV m_Other;  void f_Set(KA CV &_r) { m_c = _r; } ~T49() { g_V = m_c; } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_c' can refer to what 'T49' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T49 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T49' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B50 { CFo m_fc; CV m_Other;  B50(KA CV &_r) { m_fc = _r.m_f; } ~B50() { g_f = m_fc; } // W a copy of a part
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_fc' can refer to what 'B50' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B50 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B50' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T50 { CFo m_fc; CV m_Other;  void f_Set(KA CV &_r) { m_fc = _r.m_f; } ~T50() { g_f = m_fc; } // W a copy of a part
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_fc' can refer to what 'T50' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T50 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T50' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B51 { CFo m_fc; CV m_Other;  B51(KA CV &_r) { CV c = _r; m_fc = c.m_f; } ~B51() { g_f = m_fc; } // W a copy of a local copy's part
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_fc' can refer to what 'B51' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B51 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B51' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T51 { CFo m_fc; CV m_Other;  void f_Set(KA CV &_r) { CV c = _r; m_fc = c.m_f; } ~T51() { g_f = m_fc; } // W a copy of a local copy's part
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_fc' can refer to what 'T51' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T51 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T51' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B52 { CV m_c; CV m_Other;  B52(KA CV &_r) { _r.f_ForEach([&](CFo &f) { m_c.m_f = f; }); } ~B52() { g_V = m_c; } // W a visitor
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'm_c' can refer to what 'B52' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B52 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B52' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T52 { CV m_c; CV m_Other;  void f_Set(KA CV &_r) { _r.f_ForEach([&](CFo &f) { m_c.m_f = f; }); } ~T52() { g_V = m_c; } // W a visitor
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_c' can refer to what 'T52' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T52 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T52' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B53 { CFo m_fc; CV m_Other;  B53(KA CV &_r) { m_fc = [&] { (void)_r; }; } ~B53() { g_f = m_fc; } // W a closure that captures it
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_fc' can refer to what 'B53' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B53 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B53' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T53 { CFo m_fc; CV m_Other;  void f_Set(KA CV &_r) { m_fc = [&] { (void)_r; }; } ~T53() { g_f = m_fc; } // W a closure that captures it
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_fc' can refer to what 'T53' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part{{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T53 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T53' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B54 { CV *m_p; CV m_Other;  B54(KA CV &_r) { CV *_pTmp = &_r; fg_SwapP(m_p, _pTmp); } ~B54() { g_V = *m_p; } // W a swap
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_p' can refer to what 'B54' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B54 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B54' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T54 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *_pTmp = &_r; fg_SwapP(m_p, _pTmp); } ~T54() { g_V = *m_p; } // W a swap
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' can refer to what 'T54' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T54 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T54' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B55 { CV *m_p; CV m_Other;  B55(KA CV &_r) { CV *p; goto a; b: m_p = p; return; a: p = &_r; goto b; } ~B55() { g_V = *m_p; } // W a goto
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' can refer to what 'B55' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B55 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B55' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct T55 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { CV *p; goto a; b: m_p = p; return; a: p = &_r; goto b; } ~T55() { g_V = *m_p; } // W a goto
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'm_p' can refer to what 'T55' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T55 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T55' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct B56 { CV *m_p; CV m_Other;  B56(KA CV &_r) { try { throw &_r; } catch (CV *p) { m_p = p; } } ~B56() { g_V = *m_p; } // W an exception
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' can refer to what 'B56' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B56 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B56' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T56 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { try { throw &_r; } catch (CV *p) { m_p = p; } } ~T56() { g_V = *m_p; } // W an exception
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'm_p' can refer to what 'T56' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T56 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T56' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct B57 { CV *m_p; CV m_Other;  B57(KA CV &_r) { static CV *s_p; s_p = &_r; m_p = s_p; } ~B57() { g_V = *m_p; } // W a static on the way
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_p' can refer to what 'B57' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: B57 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'B57' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct T57 { CV *m_p; CV m_Other;  void f_Set(KA CV &_r) { static CV *s_p; s_p = &_r; m_p = s_p; } ~T57() { g_V = *m_p; } // W a static on the way
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_p' can refer to what 'T57' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: T57 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'T57' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct I01 { CV &m_r; CV m_Other; I01(KA CV &_r) : m_r(_r) {} ~I01() { g_V = m_r; } // W init: a reference
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_r' can refer to what 'I01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I02 { CV *m_p; CV m_Other; I02(KA CV &_r) : m_p(&_r) {} ~I02() { g_V = *m_p; } // W init: a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_p' can refer to what 'I02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I03 { CV *m_p; CV m_Other; I03(KA CV &_r) : m_p(g_b ? &_r : nullptr) {} ~I03() { g_V = *m_p; } // W init: conditional
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_p' can refer to what 'I03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I04 { CPl m_i; CV m_Other; I04(KA CV &_r) : m_i{&_r} {} ~I04() { g_V = *m_i.m_p; } // W init: braces
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_i' can refer to what 'I04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I05 { CHoldP m_h; CV m_Other; I05(KA CV &_r) : m_h(&_r) {} ~I05() { g_V = *m_h.m_p; } // W init: a member's constructor
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_h' can refer to what 'I05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I06 { CHoldU m_h; CV m_Other; I06(KA CV &_r) : m_h(&_r) {} ~I06() { g_V = *m_h.m_p; } // W init: one without a body
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_h' can refer to what 'I06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I07 { CV *m_a[2]; CV m_Other; I07(KA CV &_r) : m_a{nullptr, &_r} {} ~I07() { g_V = *m_a[1]; } // W init: an array
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_a' can refer to what 'I07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I08 { CV *m_p; CV m_Other; I08(KA CV &_r) : m_p(fg_IdU(&_r)) {} ~I08() { g_V = *m_p; } // W init: an undeclared result
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_p' can refer to what 'I08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I09 { CV *m_p; CV m_Other; I09(KA CV &_r) : m_p([&] { return &_r; }()) {} ~I09() { g_V = *m_p; } // W init: a closure's result
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_p' can refer to what 'I09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I10 { CV m_c; CV m_Other; I10(KA CV &_r) : m_c(_r) {} ~I10() { g_V = m_c; } // W init: a copy
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_c' can refer to what 'I10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I10 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I11 { CV &m_r; CV *m_p = &m_r; CV m_Other; I11(KA CV &_r) : m_r(_r) {} ~I11() { g_V = *m_p; } // W init: a default member initializer from the other
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'm_p' can refer to what 'I11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I11 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct I12 { std::unique_ptr<CV> m_u; CV m_Other; I12(KA CV &_r) : m_u(&_r) {} ~I12() { g_V = *m_u; } // W init: a wrapper
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_u' can refer to what 'I12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: I12 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'I12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D01b { CV *m_p; void f_B(CV &_x) { m_p = &_x; } }; struct D01 : D01b { CV m_Other; D01(KA CV &_r) { f_B(_r); } ~D01() { g_V = *m_p; } // W a base's method, seen
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'm_p' can refer to what 'D01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D01 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D02b { CV *m_p; void f_B(CV &_x); }; struct D02 : D02b { CV m_Other; D02(KA CV &_r) { f_B(_r); } ~D02() { g_V = *m_p; } // W a base's method, not seen
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_p' can refer to what 'D02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D02 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D03b { CV *m_p; D03b(CV *_x) : m_p(_x) {} }; struct D03 : D03b { CV m_Other; D03(KA CV &_r) : D03b(&_r) {} ~D03() { g_V = *m_p; } // W a base's constructor
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'm_p' can refer to what 'D03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D03 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D04 { CV *m_p; CV m_Other; D04(KA CV &_r) : D04(&_r, 1) {} D04(CV *_x, int) : m_p(_x) {} ~D04() { g_V = *m_p; } // W a delegated one
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'm_p' can refer to what 'D04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D04 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D05b { virtual void f_V(CV &_x) = 0; }; struct D05 : D05b { CV *m_p; CV m_Other; void f_On(KA CV &_r) { static_cast<D05b *>(this)->f_V(_r); } void f_V(CV &_x) override { m_p = &_x; } ~D05() { g_V = *m_p; } // W a virtual call
// CHECK-MESSAGES: :[[@LINE-1]]:206: warning: 'm_p' can refer to what 'D05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D05 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct D06 { CV *m_p; CV m_Other; D06(KA CV &_r) { friend_Set(*this, _r); } friend void friend_Set(D06 &_s, CV &_x) { _s.m_p = &_x; } ~D06() { g_V = *m_p; } // W a friend given both
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'm_p' can refer to what 'D06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D06 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct D07 { CV *m_p; CV m_Other; template <typename T> D07(KA T &&_r) { m_p = &_r; } ~D07() { g_V = *m_p; } // W a constructor template
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_p' can refer to what 'D07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; inline void D07_u() { CV C; D07 g(C); } // W known false, by the type: D07 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D08 { CV *m_p; CV m_Other; template <typename ...T> D08(KA T &&..._r) { ((m_p = &_r), ...); } ~D08() { g_V = *m_p; } // W a pack
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_p' can refer to what 'D08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; inline void D08_u() { CV C; D08 g(C); } // W known false, by the type: D08 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D09 { CV *m_p; CV m_Other; void f_A(KA CV &_r) { f_C(_r, 2); } void f_C(CV &_x, int _n) { if (_n) f_C(_x, _n - 1); else m_p = &_x; } ~D09() { g_V = *m_p; } // W a recursive helper
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'm_p' can refer to what 'D09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
	void f_Oth() { g_V = m_Other; } }; // W known false, by the type: D09 other
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Other' can refer to what 'D09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct D10 { CV *m_p; CV m_Other; template <typename T> void f_T(KA T &_r); ~D10() { g_V = *m_p; } // C known limit (a defect), silent: a template never made
	void f_Oth() { g_V = m_Other; } }; // C D10 other
