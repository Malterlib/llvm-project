// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U3): "has its value" is one predicate
// asked by every read: a copy of a member not made yet gives the annotated
// members it copies what has no value (reported at the copy); nothing of the
// object has its value in a base's initializer.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
struct CSub { DMibStaticStorage int const *m_p = &gc_X; };
struct CHolder { CHolder(DMibStaticStorage int const *_p) : m_p(_p) {} DMibStaticStorage int const *m_p = nullptr; };
// copy of a not-yet-constructed member into an earlier sub-object, then read
struct CD1
{
	CD1(int) : m_Before(m_After), m_pFirst(m_Before.m_p) {}
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	CSub m_Before;
	DMibStaticStorage int const *m_pFirst = &gc_X;
	CSub m_After;
};
// base copied from a member that is constructed after the bases
struct CD2 : CSub, CHolder
{
	CD2(int) : CSub(m_Later), CHolder(m_p_of()) {}
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int const *m_p_of() const;
	CSub m_Later;
};
struct CD3 : CSub, CHolder
{
	CD3(int) : CSub(m_Later), CHolder(CSub::m_p) {}
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	CSub m_Later;
};
// earlier member initialized from a later annotated member directly
struct CD4
{
	CD4(int) : m_pEarly(m_pLate), m_pFirst(m_pEarly) {}
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_pEarly' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	DMibStaticStorage int const *m_pEarly = &gc_X;
	DMibStaticStorage int const *m_pFirst = &gc_X;
	DMibStaticStorage int const *m_pLate = &gc_X;
};
