// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Only declared. The fourth reviewer's: an erased callable behind a plain pointer.
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
#define KA DMibKeepsArgument
#define SF(K) K(); K(K const &); K &operator = (K const &);
struct CHd { int m_nRefs; void (*m_pfDestroy)(CHd *); void (*m_pfRun)(CHd *); }; template <typename T> struct TCHd : CHd { T m_t; TCHd(T const &_t) : m_t(_t) {} };
struct CTask { SF(CTask) template <typename T> void f_Set(KA T const &_t) { m_p = new TCHd<T>(_t); } void f_Run() { m_p->m_pfRun(m_p); } CHd *m_p = nullptr; }; inline CTask g_Task;
struct U01 { CTask m_T; template <typename F> void s(KA F const &_f) B({ m_T.f_Set(_f); }) void o() { g_Task = m_T; } }; inline void U01_u() { int L = 0; U01 u; u.s([&] { ++L; }); u.o(); } // W a task: a header with functions, the closure behind it
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'm_T' can refer to what 'U01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct CTask2 { SF(CTask2) template <typename T> CTask2(KA T const &_t) : m_p(new TCHd<T>(_t)) {} CHd *m_p = nullptr; }; inline CTask2 g_Task2;
struct U02 { CTask2 m_T; template <typename F> void s(KA F const &_f) B({ m_T = CTask2(_f); }) void o() { g_Task2 = m_T; } }; inline void U02_u() { int L = 0; U02 u; u.s([&] { ++L; }); u.o(); } // W the same by a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_T' can refer to what 'U02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct U03 { CTask m_T; CHd *m_q; template <typename F> void s(DMibKeepsArgumentIn(m_T) F const &_f) B({ m_T.f_Set(_f); }) void o() { g_Task = m_T; } }; inline void U03_u() { int L = 0; U03 u; u.s([&] { ++L; }); u.o(); } // W the member named
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'm_T' can refer to what 'U03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct U04 { CHd *m_p; template <typename F> void s(KA F const &_f) B({ m_p = new TCHd<F>(_f); }) void o() { extern CHd *g_pHd; g_pHd = m_p; } }; inline void U04_u() { int L = 0; U04 u; u.s([&] { ++L; }); u.o(); } // C known limit (a defect), silent: the header itself
template <typename T> struct TCVc { T *m_pE; int m_n; template <typename U> void f_Insert(KA U &&_u); }; inline TCVc<int> g_Vi; inline TCVc<char> g_Vc;
struct CV { int *m_p; void (*m_pf)(); CV *m_pN; }; struct U05 { TCVc<int> m_V; CV *m_p; U05(KA CV &_v); void o() { g_Vi = m_V; } }; // W known false, by the type: a container of numbers beside, a setter of any type
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'm_V' can refer to what 'U05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
