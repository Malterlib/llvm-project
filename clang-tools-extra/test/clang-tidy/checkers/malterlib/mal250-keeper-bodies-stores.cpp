// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Each way to store what a class keeps in static storage, and what is no such store (R126). W: reported, C: clean.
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
struct S01 { R(S01) ~S01() { g_V = m_r; } }; USE(S01) // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S02 { R(S02) ~S02() { g_aV[1] = m_r; } }; USE(S02) // W an element of a global
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_r' can refer to what 'S02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S03 { R(S03) ~S03() { g_Gl.m_v = m_r; } }; USE(S03) // W a member of a global
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' can refer to what 'S03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S04 { R(S04) ~S04() { t_V = m_r; } }; USE(S04) // W a thread-local
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S05 { R(S05) ~S05() { static CV s_V; s_V = m_r; } }; USE(S05) // W a static assigned
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_r' can refer to what 'S05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S06 { R(S06) ~S06() { static CV s_V(m_r); } }; USE(S06) // W a static made of it
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_r' can refer to what 'S06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S07 { R(S07) ~S07() { static CV &s_r = m_r; (void)s_r; } }; USE(S07) // W a static reference
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_r' can refer to what 'S07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S08 { R(S08) ~S08() { CGl::ms_v = m_r; } }; USE(S08) // W a static member
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_r' can refer to what 'S08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S09 { R(S09) ~S09() { CGl::ms_p = &m_r; } }; USE(S09) // W its address in a static member
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_r' can refer to what 'S09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S10 { R(S10) ~S10() { g_pV = &m_r; } }; USE(S10) // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_r' can refer to what 'S10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S11 { R(S11) ~S11() { g_apV[0] = &m_r; } }; USE(S11) // W its address in an element
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' can refer to what 'S11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S12 { R(S12) ~S12() { g_f = m_r.m_f; } }; USE(S12) // W a part
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S13 { R(S13) ~S13() { g_f = m_r.f_Get(); } }; USE(S13) // W by its getter
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S14 { R(S14) ~S14() { g_f = *m_r.f_Ptr(); } }; USE(S14) // W by its pointer getter
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S15 { R(S15) ~S15() { CV &r = m_r; g_V = r; } }; USE(S15) // W through a reference
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_r' can refer to what 'S15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S16 { R(S16) ~S16() { CV D = m_r; g_V = D; } }; USE(S16) // W through a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_r' can refer to what 'S16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S17 { R(S17) ~S17() { CV *p = &m_r; g_V = *p; } }; USE(S17) // W through a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_r' can refer to what 'S17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S18 { R(S18) ~S18() { g_rV = m_r; } }; USE(S18) // W through a global reference
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_r' can refer to what 'S18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S19 { R(S19) ~S19() { CV &r = g_V; r = m_r; } }; USE(S19) // W into a local name of a global
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_r' can refer to what 'S19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S20 { R(S20) ~S20() { CV *p = &g_V; *p = m_r; } }; USE(S20) // W into what a local pointer to a global names
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_r' can refer to what 'S20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S21 { R(S21) ~S21() { g_V = static_cast<CV &&>(m_r); } }; USE(S21) // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S22 { R(S22) ~S22() { fg_Swap(g_V, m_r); } }; USE(S22) // W swapped with a global
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_r' can refer to what 'S22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S23 { R(S23) ~S23() { g_V.f_Insert(static_cast<CFo &&>(m_r.m_f)); } }; USE(S23) // W inserted into a global
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_r' can refer to what 'S23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S24 { R(S24) ~S24() { g_Gl.f_Set(m_r); } }; USE(S24) // W given to a keeping member of a global
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' can refer to what 'S24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S25 { R(S25) ~S25() { g_V = g_b ? m_r : CV(); } }; USE(S25) // W on one arm
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S26 { R(S26) ~S26() { auto l = [&] { g_V = m_r; }; l(); } }; USE(S26) // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_r' can refer to what 'S26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S27 { R(S27) ~S27() { [this] { g_V = m_r; }(); } }; USE(S27) // W in a closure with this
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'S27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S28 { R(S28) ~S28() { g_pV = new CV(m_r); } }; USE(S28) // W a copy on the heap, its address in a global
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_r' can refer to what 'S28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S29 { R(S29) ~S29() { g_V = CV(m_r); } }; USE(S29) // W a temporary copy
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'S29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S30 { R(S30) ~S30() { fg_Gl().m_v = m_r; } }; USE(S30) // W into what a call gives
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_r' can refer to what 'S30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S31 { R(S31) ~S31() { fg_GV() = m_r; } }; USE(S31) // W into a reference a call gives
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_r' can refer to what 'S31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S32 { R(S32) ~S32() { m_r.f_ForEach([](CFo &f) { g_f = f; }); } }; USE(S32) // W a visitor that stores it
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_r' can refer to what 'S32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S33 { R(S33) ~S33() { fg_Assign(g_V, m_r); } }; USE(S33) // W by a helper given a global: undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_r' can refer to what 'S33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S34 { R(S34) ~S34() { __builtin_memcpy(&g_V, &m_r, sizeof(CV)); } }; USE(S34) // W its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_r' can refer to what 'S34' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S35 { R(S35) ~S35() { g_Gl = CGl{m_r, nullptr, CFo()}; } }; USE(S35) // W in an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_r' can refer to what 'S35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S36 { R(S36) ~S36() { auto &[f, n] = m_r; g_f = f; } }; USE(S36) // W by a binding
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_r' can refer to what 'S36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S37 { R(S37) ~S37() { for (auto *p = &m_r; p; p = nullptr) g_V = *p; } }; USE(S37) // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_r' can refer to what 'S37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S38 { R(S38) ~S38() { if (CV *p = &m_r) g_pV = p; } }; USE(S38) // W its address through a local
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_r' can refer to what 'S38' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S39 { PT(S39) ~S39() { g_V = *m_p; } }; USE(S39) // W a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_p' can refer to what 'S39' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S40 { PT(S40) ~S40() { m_p = &g_aV[0]; g_V = *m_p; } }; USE(S40) // W pointed elsewhere first: not told
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' can refer to what 'S40' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S41 { PT(S41) ~S41() { g_pV = m_p; } }; USE(S41) // W the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' can refer to what 'S41' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S42 { PT(S42) ~S42() { g_pV = &*m_p; } }; USE(S42) // W the pointer, re-taken
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' can refer to what 'S42' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct S43 { PT(S43) ~S43() { g_f = m_p->m_f; } }; USE(S43) // W a part by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_p' can refer to what 'S43' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct P01 { R(P01) CV &f_Get() { return m_r; } }; USE(P01) // C a getter
struct P02 { R(P02) CV const &f_GetC() const { return m_r; } }; USE(P02) // C a const getter
struct P03 { R(P03) CFo f_Copy() { return m_r.m_f; } }; USE(P03) // C a copy of a part returned
struct P04 { R(P04) void f_On() { fg_UndC(m_r); } }; USE(P04) // C given on, undeclared to const
struct P05 { R(P05) void f_On() { fg_Und(m_r); } }; USE(P05) // C given on, changeably
struct P06 { R(P06) void f_On() { throw m_r; } }; USE(P06) // C thrown
struct P07 { R(P07) void f_To(CV &_o) { _o = m_r; } }; USE(P07) // C into a parameter
struct P08 { R(P08) void f_W() { m_r = g_V; } }; USE(P08) // C a global written INTO the target
struct P09 { R(P09) void f_W() { m_r.f_Insert(CFo(g_f)); } }; USE(P09) // C a global part inserted into it
struct P10 { R(P10) void f_W() { fg_Swap(m_r, *(new CV)); } }; USE(P10) // C swapped with a new one
struct P11 { R(P11) CV m_c; void f_Keep() { m_c = m_r; } }; USE(P11) // C into its own member
struct P12 { R(P12) void f_N() { g_n = m_r.m_n; } }; USE(P12) // C a number
struct P13 { R(P13) void f_B() { g_b = &m_r == g_pV; } }; USE(P13) // C a test into a global
struct P14 { R(P14) auto f_L() { return [this] { m_r.f_Run(); }; } }; USE(P14) // C a closure returned
struct P15 { R(P15) void f_S() { static int s_n = m_r.m_n; (void)s_n; } }; USE(P15) // C a number in a static
struct P16 { PT(P16) CV *m_pN; void f_Next() { m_p = m_pN; } }; USE(P16) // C the pointer moved on to another
struct P17 { PT(P17) void f_Next() { ++m_p; } }; USE(P17) // C the pointer stepped
struct P18 { PT(P18) void f_Clear() { m_p = nullptr; } }; USE(P18) // C the pointer cleared
struct P19 { PT(P19) void f_Next() { m_p = m_p + 1; } }; USE(P19) // C the pointer stepped from itself
