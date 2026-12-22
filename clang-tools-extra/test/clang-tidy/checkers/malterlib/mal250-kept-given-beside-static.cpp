// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What an object keeps, given on in a call that also gets a static object changeably (R215 (b)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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
struct COut { CV m_v; void f_Put(CV const &_v); void f_Look(CV const &_v) const; }; inline COut g_Out; template <typename T> void fg_UndTo(CV *_p, T const &_v); CV fg_Made(CV const &_v); void fg_Count(int &_n, CV const &_v); void fg_Look(CV &_o, DMibNotGivenBack CV const &_v); bool fg_Same(CV const &_a, CV const &_b);
struct G01 { R(G01) ~G01() { fg_Assign(g_V, m_r); } }; USE(G01) // C|W into a global given changeably (R215 (b)) (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'G01' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G02 { R(G02) ~G02() { fg_UndTo(&g_V, m_r); } }; USE(G02) // C|W by its address (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'G02' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G03 { R(G03) ~G03() { fg_UndTo(g_pV, m_r.m_f); } }; USE(G03) // C|W a part of it (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'G03' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G04 { R(G04) ~G04() { g_Out.f_Put(m_r); } }; USE(G04) // C|W into the global it is called on (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:42: warning: 'm_r' can refer to what 'G04' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G05 { R(G05) ~G05() { CV &r = g_V; fg_Assign(r, m_r); } }; USE(G05) // C|W by a local name (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:56: warning: 'm_r' can refer to what 'G05' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G06 { R(G06) ~G06() { CV D = m_r; fg_Assign(g_V, D); } }; USE(G06) // C|W by a copy (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: 'm_r' can refer to what 'G06' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct G07 { R(G07) ~G07() { fg_UndTo(&g_V, *m_r.f_Ptr()); } }; USE(G07) // C|W by its pointer getter (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'G07' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C08 { R(C08) ~C08() { CV D = fg_Made(m_r); fg_Assign(g_V, D); } }; USE(C08) // C a value that a call gave: not told (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C01 { R(C01) ~C01() { fg_UndC(m_r); } }; USE(C01) // C given on alone (R126) (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C02 { R(C02) ~C02() { fg_Count(g_n, m_r); } }; USE(C02) // C a number holds none of it (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C03 { R(C03) ~C03() { fg_Look(g_V, m_r); } }; USE(C03) // C declared not to give it back (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C04 { R(C04) ~C04() { CV D; fg_Assign(D, m_r); } }; USE(C04) // C into a local (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C05 { R(C05) ~C05() { fg_Same(g_V, m_r); } }; USE(C05) // C the global by const (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C06 { R(C06) ~C06() { g_Out.f_Look(m_r); } }; USE(C06) // C a const member function (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct C07 { R(C07) ~C07() { fg_Assign(m_r, g_V); } }; USE(C07) // C the other way (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
