// RUN: %check_clang_tidy -check-suffix=PARAMETER -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 338, keeps-function finding 1: an explicitly specialized member
// class of a class template, `template <> struct TCOuter<int>::CInner`, also
// one level deeper, is an explicit specialization: only its own class-level
// annotation counts; an implicit member class keeps its pattern's (lines
// marked // W must warn in one of the checks, // C must stay clean in all).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
template <class T> struct TCOuter
{
	struct DMibKeepsGivenFunction CKeeper { template <class F> CKeeper(F) {} };
	struct DMibIntrusiveLink CLink { CLink *m_pNext = nullptr; };
	struct DMibIntrusiveCollection CList
	{
		using value_type = CEntry;
		CEntry *f_GetFirst();
		CEntry const *f_GetFirst() const;
		void f_InsertLast(CEntry &_Entry);
		void f_Clear();
	};
	struct CMiddle
	{
		struct DMibKeepsGivenFunction CKeeper { template <class F> CKeeper(F) {} };
		struct DMibIntrusiveLink CLink { CLink *m_pNext = nullptr; };
	};
};
template <> struct TCOuter<int>::CKeeper { template <class F> CKeeper(F) {} };
template <> struct TCOuter<int>::CLink { int *m_pOwned = nullptr; };
template <> struct TCOuter<int>::CList
{
	CEntry m_Copy;
	using value_type = CEntry;
	CEntry *f_GetFirst();
	CEntry const *f_GetFirst() const;
	void f_InsertLast(CEntry &_Entry);
	void f_Clear();
};
template <> struct TCOuter<int>::CMiddle::CKeeper { template <class F> CKeeper(F) {} };
template <> struct TCOuter<int>::CMiddle::CLink { int *m_pOwned = nullptr; };

// The keeper.
struct CF { TCFuture<int> operator()() const; };
DMibKeepsGivenFunction void fg_Implicit(CF _f) { TCOuter<char>::CKeeper Keep(_f); } // C
DMibKeepsGivenFunction void fg_Explicit(CF _f) { TCOuter<int>::CKeeper Keep(_f); } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:77: warning: 'fg_Explicit' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
DMibKeepsGivenFunction void fg_DeepImplicit(CF _f) { TCOuter<char>::CMiddle::CKeeper Keep(_f); } // C
DMibKeepsGivenFunction void fg_DeepExplicit(CF _f) { TCOuter<int>::CMiddle::CKeeper Keep(_f); } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:90: warning: 'fg_DeepExplicit' is declared to keep the callable it is given (DMibKeepsGivenFunction), b{{.*}}

// The link (VERIFY-GRAMMAR F).
struct CImplicitLinked { int m_Value = 0; TCOuter<char>::CLink m_Link; };
struct CExplicitLinked { int m_Value = 0; TCOuter<int>::CLink m_Link; };
struct CDeepImplicitLinked { int m_Value = 0; TCOuter<char>::CMiddle::CLink m_Link; };
struct CDeepExplicitLinked { int m_Value = 0; TCOuter<int>::CMiddle::CLink m_Link; };
TCFuture<int> fg_ImplicitLink(DMibStaticStorage CImplicitLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_ExplicitLink(DMibStaticStorage CExplicitLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:72: warning: TCFuture coroutine 'fg_ExplicitLink' uses '_p' after a suspension, but it takes it as 'con{{.*}}
TCFuture<int> fg_DeepImplicitLink(DMibStaticStorage CDeepImplicitLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_DeepExplicitLink(DMibStaticStorage CDeepExplicitLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:80: warning: TCFuture coroutine 'fg_DeepExplicitLink' uses '_p' after a suspension, but it takes it as {{.*}}

// The collection.
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCOuter<char>::CList mp_Implicit; // C
	DMibActorEntriesOf(mp_Pool) TCOuter<int>::CList mp_Explicit; // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:50: warning: 'mp_Explicit' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusiv{{.*}}
};
