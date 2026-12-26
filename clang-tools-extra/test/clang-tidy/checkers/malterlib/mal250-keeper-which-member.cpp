// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Which member keeps what a class is given to keep (DMibKeepsArgument on a constructor or a setter): the parameters name none
// (DMibKeepsArgumentIn), so every member that can lead to it counts (R373 (a)), the same with the bodies in sight (S) and only declared (D).
// W: a defect, C: right; a C line that is reported is answered by naming the member.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#define I(...) : __VA_ARGS__ {}
#else
#define B(...) ;
#define I(...) ;
#endif
#define KA DMibKeepsArgument
struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; }; struct CO { CFo m_f; }; struct CNum { int m_i; };
inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; inline CO g_O; inline CV const *g_pcV; inline CNum g_N; void fg_Kp(KA CV &_v); void fg_Look(CV const &_v);
struct CHb { virtual ~CHb(); }; template <typename F> struct CHi : CHb { F m_f; CHi(F const &_f) : m_f(_f) {} }; struct CF2 { CHb *m_p; CF2(); CF2(CHb *_p); CF2(CF2 const &); CF2 &operator = (CF2 const &); void operator () () const; }; inline CF2 g_f2;
struct CBy { alignas(8) unsigned char m_a[32]; void operator () () const; }; inline CBy g_By; struct CPv { void *m_p; }; inline CPv g_Pv; struct CNo { unsigned long m_h; }; inline CNo g_No;
struct K01 { CV *m_p; K01(KA CV &_r) I(m_p(&_r))
	void o() { g_pV = m_p; } }; // W the member that keeps it
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_p' can refer to what 'K01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_p' can refer to what 'K01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K02 { CV *m_p; CV m_O; K02(KA CV &_r) I(m_p(&_r))
	void o() { g_V = m_O; } }; // C another member of the type
// CHECK-MESSAGES-D: :[[@LINE-1]]:19: warning: 'm_O' can refer to what 'K02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: 'm_O' can refer to what 'K02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K03 { CV *m_p; int m_n; CNum m_N; K03(KA CV &_r) I(m_p(&_r))
	void o() { g_n = m_n; g_N = m_N; } }; // C numbers
struct K04 { CV *m_p; CFo m_f; K04(KA CV &_r) I(m_p(&_r))
	void o() { g_f = m_f; } }; // C another type that can hold anything
// CHECK-MESSAGES-D: :[[@LINE-1]]:19: warning: 'm_f' can refer to what 'K04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: 'm_f' can refer to what 'K04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K05 { CV m_v; void s(KA CV const &_r) B({ m_v = _r; })
	void o() { g_V = m_v; } }; // W kept by value, a setter
// CHECK-MESSAGES-S: :[[@LINE-1]]:19: warning: 'm_v' can refer to what 'K05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:19: warning: 'm_v' can refer to what 'K05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K06b { CV *m_p; K06b(KA CV &_r) I(m_p(&_r)) }; struct K06 : K06b { CV m_O; K06(KA CV &_r) I(K06b(_r))
	void o() { g_V = m_O; } }; // C the base keeps it
// CHECK-MESSAGES-D: :[[@LINE-1]]:19: warning: 'm_O' can refer to what 'K06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: 'm_O' can refer to what 'K06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K07 : K06b { CV m_O; using K06b::K06b;
	void o() { g_V = m_O; } }; // C its own member, the base keeps
struct K08 : K06b { using K06b::K06b;
	void o() { g_pV = m_p; } }; // W the base's member
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_p' can refer to what 'K08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_p' can refer to what 'K08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K09 { CF2 m_f; template <typename F> void s(KA F const &_f) B({ m_f = CF2(new CHi<F>(_f)); })
	void o() { g_f2 = m_f; } }; inline void K09_u() { int L = 0; K09 k; k.s([&] { ++L; }); k.o(); } // W erased by a base pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'K09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'K09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K10 { CBy m_f; template <typename F> void s(KA F const &_f) B({ new ((void *)m_f.m_a) F(_f); })
	void o() { g_By = m_f; } }; inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; } inline void K10_u() { int L = 0; K10 k; k.s([&] { ++L; }); k.o(); } // W erased in bytes
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'K10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'K10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K11 { CPv m_f; void s(KA CV &_f) B({ m_f.m_p = &_f; })
	void o() { g_Pv = m_f; } }; // W a void pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'K11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'K11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K12 { CNo m_f; void s(KA CV &_f) B({ m_f.m_h = (unsigned long)&_f; })
	void o() { g_No = m_f; } }; // W? as a number
struct K13 { CO m_o; void s(KA CV &_f) B({ m_o.m_f = _f.m_f; })
	void o() { g_O = m_o; } }; // W a part of it in another class
// CHECK-MESSAGES-S: :[[@LINE-1]]:19: warning: 'm_o' can refer to what 'K13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:19: warning: 'm_o' can refer to what 'K13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K14 { CV *m_p; CV *m_q; CV *m_r; CV m_a, m_b, m_c; K14(KA CV &_r) I(m_p(&_r))
	void o1() { g_pV = m_q; }  // C
// CHECK-MESSAGES-D: :[[@LINE-1]]:21: warning: 'm_q' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:21: warning: 'm_q' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
	void o2() { g_pV = m_r; }  // C
// CHECK-MESSAGES-D: :[[@LINE-1]]:21: warning: 'm_r' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:21: warning: 'm_r' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
	void o3() { g_V = m_a; }   // C
// CHECK-MESSAGES-D: :[[@LINE-1]]:20: warning: 'm_a' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:20: warning: 'm_a' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
	void o4() { g_V = m_b; }   // C
// CHECK-MESSAGES-D: :[[@LINE-1]]:20: warning: 'm_b' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:20: warning: 'm_b' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
	void o5() { g_V = m_c; }   // C
// CHECK-MESSAGES-D: :[[@LINE-1]]:20: warning: 'm_c' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:20: warning: 'm_c' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
	void o6() { g_pV = m_p; } }; // W
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_p' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_p' can refer to what 'K14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct K15 { CV m_a; CV m_b; K15(KA CV const &_r) I(m_a(_r))
	void o() { m_b = g_V; fg_Look(m_b); } }; // C the other member filled and lent
struct K16 { CV *m_p; CV m_O; K16(CV &_r) I(m_p(&_r))
	void o() { g_V = m_O; } }; // C nothing declared to keep
struct K17 { CV m_a; K17() = default; K17(K17 const &) = default; K17 &operator = (K17 const &) = default;
	void o() { g_V = m_a; } }; // C only the compiler's
struct K18 { CV *m_p; static CV ms_O; K18(KA CV &_r) I(m_p(&_r))
	void o() { g_V = ms_O; } }; // C a static member
struct K19 { CV *m_p; CV m_O; K19(KA CV &_r) I(m_p(&_r))
	CV f_Give() { return m_O; } }; // C given back by value
struct K20 { K20 *m_pNext; CV *m_p; K20(KA CV &_r) I(m_p(&_r))
	void o(K20 *&_r) { _r = m_pNext; } }; // C a list's link
struct K21 { struct CIn { CV *m_q; } m_In; CV *m_p; K21(KA CV &_r) I(m_p(&_r))
	void o() { g_pV = m_In.m_q; } }; // C a member of a member
// CHECK-MESSAGES-D: :[[@LINE-1]]:20: warning: 'm_In' can refer to what 'K21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it h{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:20: warning: 'm_In' can refer to what 'K21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
