// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- \
// RUN:   -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -ftemplate-depth=1200

#include "malterlib-actor-phase.h"
#define KA DMibKeepsArgument

// What a class can hold is asked of each class once, however deep classes hold classes by
// value or derive from each other, and the same for those that lead back to each other.

template <typename T> struct TList { TList(); TList(TList const &); ~TList(); T *begin(); T *end(); void f_Remove(T const &_r); T *m_pBegin; T *m_pEnd; };
struct COther { int *m_p; }; struct CNumbers { int m_a; float m_b; };
inline COther g_Other; inline CNumbers g_Numbers;

// by value, a thousand deep
template <int n> struct TNest { TNest<n - 1> m_Inner; TNest<n - 1> *m_pNext; }; template <> struct TNest<0> { int *m_p; };
inline TNest<999> *g_pNest;
struct CNest { void f_Set(KA TNest<1000> *_p) { m_p = _p; } TNest<1000> *m_p; COther m_Other; CNumbers m_Numbers;
	void f_a() { g_pNest = m_p->m_pNext; } // W what is kept
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_p' can refer to what 'CNest' is given to keep only as long as the object lives (DMibKeepsArgument)
	void f_b() { g_Other = m_Other; } // C another class
	void f_c() { g_Numbers = m_Numbers; } }; // C numbers

// by a base
template <int n> struct TBase : TBase<n - 1> { TBase<n - 1> *m_pNext; }; template <> struct TBase<0> { int *m_p; };
inline TBase<999> *g_pBase;
struct CBase { void f_Set(KA TBase<1000> *_p) { m_p = _p; } TBase<1000> *m_p; COther m_Other;
	void f_a() { g_pBase = m_p->m_pNext; } // W what is kept
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_p' can refer to what 'CBase' is given to keep only as long as the object lives (DMibKeepsArgument)
	void f_b() { g_Other = m_Other; } }; // C another class

// classes that lead back to each other: of numbers only, and one of them with a pointer
struct CLoopB; struct CLoopA { TList<CLoopB> m_b; int m_n; }; struct CLoopB { TList<CLoopA> m_a; CNumbers m_n; };
struct CRingB; struct CRingC; struct CRingA { TList<CRingB> m_b; int m_n; }; struct CRingB { TList<CRingA> m_a; TList<CRingC> m_c; }; struct CRingC { TList<CRingA> m_a; int *m_p; };
inline CLoopA *g_pLoopA; inline CLoopB *g_pLoopB; inline CRingA *g_pRingA; inline CRingB *g_pRingB; inline CRingC *g_pRingC;
struct CRing { void f_Set(KA CRingA *_p) { m_p = _p; } CRingA *m_p; CRingB m_B; CRingC m_C; CLoopA m_LoopA; COther m_Other;
	void f_a() { g_pRingA = m_p; } // W what is kept
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_p' can refer to what 'CRing' is given to keep only as long as the object lives (DMibKeepsArgument)
	void f_b() { g_pRingB = m_B.m_a.begin()->m_b.begin(); } // W one that leads to it
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_B' can refer to what 'CRing' is given to keep only as long as the object lives (DMibKeepsArgument)
	void f_c() { g_pRingC = &m_C; } // W the last of the ring
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_C' can refer to what 'CRing' is given to keep only as long as the object lives (DMibKeepsArgument)
	void f_d() { g_pLoopA = &m_LoopA; } // C another ring
	void f_e() { g_Other = m_Other; } }; // C another class
struct CLoop { void f_Set(KA CLoopA *_p) { m_p = _p; } CLoopA *m_p; CLoopB m_B; CRingC m_Ring; CNumbers m_Numbers;
	void f_a() { g_pLoopA = m_p; } // C a ring of numbers
	void f_b() { g_pLoopB = &m_B; } // C the other of it
	void f_c() { g_pRingC = &m_Ring; } // C another ring
	void f_d() { g_Numbers = m_Numbers; } }; // C numbers
