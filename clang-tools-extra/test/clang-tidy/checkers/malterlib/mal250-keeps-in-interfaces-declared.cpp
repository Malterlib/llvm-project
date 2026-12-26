// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Only declared. The fourth reviewer's: interfaces by a pointer and by a reference; a class that says itself that it keeps.
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#define I(...) : __VA_ARGS__ {}
#else
#define B(...) ;
#define I(...) ;
#endif
#define KA DMibKeepsArgument
struct CHb { virtual ~CHb(); }; template <typename F> struct CHi : CHb { F m_f; CHi(F const &_f) : m_f(_f) {} }; inline CHb *g_pHb; struct CWr { CHb &m_r; }; inline CWr *g_pWr; struct CWp { CHb *m_p; }; inline CWp g_Wp; struct CWc { CHb const *m_p; }; struct CAn { CAn(); template <typename T> void f_Set(KA T const &_t); CAn(CAn const &); CAn &operator = (CAn const &); alignas(8) char m_a[32]; int m_i; }; inline CAn g_An;
#define US(K) inline void K##_u() { int L = 0; K k([&] { ++L; }); k.o(); }
struct T01 { CHb &m_r; template <typename F> T01(KA F const &_f) I(m_r(*new CHi<F>(_f)))
	void o() { g_pHb = &m_r; } }; US(T01) // W a reference to an interface
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_r' can refer to what 'T01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T02 { CHb *m_p; template <typename F> T02(KA F const &_f) I(m_p(new CHi<F>(_f)))
	void o() { g_pHb = m_p; } }; US(T02) // W a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_p' can refer to what 'T02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T03 { CWr m_w; template <typename F> T03(KA F const &_f) I(m_w{*new CHi<F>(_f)})
	void o() { g_pWr = new CWr(m_w); g_pHb = &m_w.m_r; } }; US(T03) // W in a member of a member
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_w' can refer to what 'T03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'm_w' can refer to what 'T03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T04 { CWp m_w; template <typename F> T04(KA F const &_f) I(m_w{new CHi<F>(_f)})
	void o() { g_Wp = m_w; } }; US(T04) // W by a pointer there
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_w' can refer to what 'T04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T05 { CAn m_f; template <typename F> T05(KA F const &_f) B({ m_f.f_Set(_f); })
	void o() { g_An = m_f; } }; US(T05) // W a class of char bytes whose setter is declared to keep
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'T05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T06 { CHb &m_r; CHb &m_s; T06(KA CHb &_r) I(m_r(_r), m_s(_r))
	void o() { g_pHb = &m_s; } }; // C known limit (a defect), silent: the same type by reference
