// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, stable-members finding 1: a copy constructor whose parameter is
// a reference to non-const can change its source, so it makes a class
// replaceable (VERIFY-GRAMMAR A7), declared and not deleted or not yet
// declared with a non-const parameter; and a loop variable by value made by
// one is a change of the element (A6). Lines marked // W must warn in one of
// the two checks, // C must stay clean in both.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR337Taking
{
	// Takes the buffer of the vector it is copied from, like auto_ptr.
	template <typename T> struct TCVector
	{
		TCVector();
		TCVector(TCVector &_Other);
		T &operator [] (int);
		T const &operator [] (int) const;
	};
}
namespace NR337
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
}
struct CDeclaredBase
{
	CDeclaredBase();
	CDeclaredBase(CDeclaredBase &) = default;
	CDeclaredBase(CDeclaredBase &&) = delete;
	CDeclaredBase &operator = (CDeclaredBase const &) = delete;
	DMibSetInConstructor NR337Taking::TCVector<int> m_InDeclared;
};
struct CImplicitBase
{
	CImplicitBase();
	// Its copy constructor not declared: `CImplicitBase(CImplicitBase &)`, of
	// its member's.
	CImplicitBase &operator = (CImplicitBase const &) = delete;
	DMibSetInConstructor NR337Taking::TCVector<int> m_InImplicit;
};
struct CConstBase
{
	CConstBase();
	CConstBase(CConstBase const &) = default;
	CConstBase(CConstBase &&) = delete;
	CConstBase &operator = (CConstBase const &) = delete;
	DMibSetInConstructor NR337::TCVector<int> m_InConst;
};
struct CApp : CActor, CDeclaredBase, CImplicitBase, CConstBase
{
	TCFuture<int> f_Declared()
	{
		int const *p = &m_InDeclared[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Implicit()
	{
		int const *p = &m_InImplicit[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Const()
	{
		int const *p = &m_InConst[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
};

// A6: a loop variable by value.
struct CTakingElement
{
	CTakingElement();
	CTakingElement(CTakingElement &_Other);
	int m_Value = 0;
};
struct CElement { int m_Value = 0; };
struct CLoops : CActor
{
	int f_Taking()
	{
		int Sum = 0;
		for (auto Element : m_Taking) // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:21: warning: 'm_Taking' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
			Sum += Element.m_Value;
		return Sum;
	}
	int f_Plain()
	{
		int Sum = 0;
		for (auto Element : m_Plain) // C
			Sum += Element.m_Value;
		return Sum;
	}
	DMibSetInConstructor TCMap<int, CTakingElement> m_Taking;
	DMibSetInConstructor TCMap<int, CElement> m_Plain;
};
