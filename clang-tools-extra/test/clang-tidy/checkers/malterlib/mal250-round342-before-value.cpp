// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 342, static-storage finding 1: "before it has its value" is an
// allow-list: while an object is being initialized nothing reached through
// it proves anything, but a non-static data member of the same class named
// directly on `this`, declared before the member being initialized, in a
// member or default member initializer of a constructor that doesn't
// delegate (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CBase
{
	CBase() = default;
	CBase(DMibStaticStorage int const *_p) : m_pBase(_p) {}
	DMibStaticStorage int const *m_pBase = &gc_X;
};
struct CSub { DMibStaticStorage int const *m_p = &gc_X; };
struct CDerived : CBase
{
	CDerived(DMibStaticStorage int const *_p) : CBase(_p) {}
	CDerived(int, int) : CDerived(m_pBase) {} // W (not reported by b1c229ce66eb) a delegating initializer
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	CDerived(long) : m_pFirst(this->m_pEarly) {} // C named on this, declared before
	CDerived(short) : m_pFirst(m_pEarly) {} // C implicitly on this
	CDerived(char) : m_pFirst((*this).m_pEarly) {} // W (not reported by b1c229ce66eb) not named directly on this
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	CDerived(bool) : m_pFirst(m_pBase) {} // W (not reported by b1c229ce66eb) a base's member
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	CDerived(double) : m_pFirst(m_Before.m_p) {} // W a sub-object's member, declared before but not named on this
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	CDerived(float) : m_pFirst(m_Sub.m_p) {} // W (not reported by b1c229ce66eb) a sub-object built later
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	CDerived(unsigned) : m_pFirst(m_pAnonymous) {} // W (not reported by b1c229ce66eb) inside an anonymous struct
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	CDerived(char16_t) : CBase(m_Sub.m_p) {} // W (not reported by b1c229ce66eb) a base initializer
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	DMibStaticStorage int const *m_pEarly = &gc_X;
	CSub m_Before;
	DMibStaticStorage int const *m_pFirst = &gc_X;
	DMibStaticStorage int const *m_pDefault = m_Sub.m_p; // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_pDefault' is declared to point to what has static storage duration (DMibStaticStorage),{{.*}}
	DMibStaticStorage int const *m_pDefaultEarly = m_pEarly; // C
	CSub m_Sub;
	struct
	{
		DMibStaticStorage int const *m_pAnonymous = &gc_X;
	};
};
struct CPair { DMibStaticStorage int const *m_pA = &gc_X; DMibStaticStorage int const *m_pB = &gc_X; };
void fg_Local()
{
	CPair X{X.m_pB, &gc_X}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	CPair Y{(&Y)->m_pB, &gc_X}; // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	(void)X;
	(void)Y;
}
