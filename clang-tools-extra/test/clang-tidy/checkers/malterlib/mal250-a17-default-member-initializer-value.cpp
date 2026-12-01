// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0: in a default member initializer, the bases and the
// members declared before its own have their values (every constructor and
// braces initialize in that order); the object itself and the members after
// it don't, so a call on it is no source.
#include "malterlib-actor-phase.h"
struct CX { int m_I = 0; };
inline CX g_X;
struct SDefault
{
	DMibStaticStorage CX const *f_Get() const { return m_pB; }
	DMibStaticStorage CX const *m_pA = f_Get(); // W: the object is being made (its member function called while m_pB has no value: a read of m_pB, Assignment 17f item 5)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'm_pB' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	DMibStaticStorage CX const *m_pB = &g_X;
};
struct SEarlier
{
	DMibStaticStorage CX const *m_pB = &g_X;
	DMibStaticStorage CX const *m_pA = m_pB; // C: a member declared before has its value
};
struct SLater
{
	DMibStaticStorage CX const *m_pA = m_pB; // W: a member declared after has none
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
	DMibStaticStorage CX const *m_pB = &g_X;
};
void fg_Make()
{
	SDefault D;
	SEarlier E{};
	SEarlier F;
	SLater G{};
	(void)D;
	(void)E;
	(void)F;
	(void)G;
}
