// RUN: %check_clang_tidy -check-suffix=PARAMETER -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, entries-of finding 1: a class-level annotation (DMibIntrusiveLink,
// DMibIntrusiveCollection, the class form of DMibKeepsGivenFunction) is read
// by one helper: an implicit instantiation has it when the pattern it is
// instantiated from (the primary template or a partial specialization)
// carries it, an explicit or partial specialization only by its own (lines
// marked // W must warn in one of the checks, // C must stay clean in all).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();

// DMibIntrusiveLink: a member of a link type doesn't keep a record from being
// deeply static (VERIFY-GRAMMAR F).
template <class T> struct DMibIntrusiveLink TCLink { T *m_pNext = nullptr; };
struct CA;
struct CB;
template <> struct TCLink<CA> { int *m_pOwned = nullptr; };
template <> struct DMibIntrusiveLink TCLink<CB> { CB *m_pNext = nullptr; };
template <class T> struct TCLink<T *> { int *m_pOwned = nullptr; };
template <class T> struct TCLinkPartial { int *m_pOwned = nullptr; };
template <class T> struct DMibIntrusiveLink TCLinkPartial<T *> { T *m_pNext = nullptr; };
struct CPrimary { int m_Value = 0; TCLink<CPrimary> m_Link; };
struct CExplicit { int m_Value = 0; TCLink<CA> m_Link; };
struct CExplicitAnnotated { int m_Value = 0; TCLink<CB> m_Link; };
struct CPartial { int m_Value = 0; TCLink<int *> m_Link; };
struct CPartialAnnotated { int m_Value = 0; TCLinkPartial<int *> m_Link; };
struct CPrimaryPlain { int m_Value = 0; TCLinkPartial<int> m_Link; };
TCFuture<int> fg_Primary(DMibStaticStorage CPrimary const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_Explicit(DMibStaticStorage CExplicit const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Explicit' uses '_p' after a suspension, but it takes it as 'const C{{.*}}
TCFuture<int> fg_ExplicitAnnotated(DMibStaticStorage CExplicitAnnotated const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_Partial(DMibStaticStorage CPartial const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Partial' uses '_p' after a suspension, but it takes it as 'const CP{{.*}}
TCFuture<int> fg_PartialAnnotated(DMibStaticStorage CPartialAnnotated const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_PrimaryPlain(DMibStaticStorage CPrimaryPlain const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:70: warning: TCFuture coroutine 'fg_PrimaryPlain' uses '_p' after a suspension, but it takes it as 'con{{.*}}

// DMibIntrusiveCollection: the intrusive form of DMibActorEntriesOf.
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct COther { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NT
{
	template <class E, class P = void> struct DMibIntrusiveCollection TCLinked { void f_InsertLast(E &_Value); E *f_GetFirst(); E const *f_GetFirst() const; void f_Clear(); };
	template <> struct TCLinked<CEntry> { CEntry m_Copy; void f_InsertLast(CEntry &_Value); CEntry *f_GetFirst(); CEntry const *f_GetFirst() const; void f_Clear(); };
	template <> struct DMibIntrusiveCollection TCLinked<COther> { void f_InsertLast(COther &_Value); COther *f_GetFirst(); COther const *f_GetFirst() const; void f_Clear(); };
	template <class E> struct TCLinked<E, int> { E m_Copy; void f_InsertLast(E &_Value); E *f_GetFirst(); E const *f_GetFirst() const; void f_Clear(); };
	template <class E, class P = void> struct TCOwning { E m_Copy; void f_InsertLast(E &_Value); E *f_GetFirst(); E const *f_GetFirst() const; void f_Clear(); };
	template <class E> struct DMibIntrusiveCollection TCOwning<E, int> { void f_InsertLast(E &_Value); E *f_GetFirst(); E const *f_GetFirst() const; void f_Clear(); };
}
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntries(Destroy) TCLinkedList<COther> mp_Others;
	DMibActorEntriesOf(mp_Pool) NT::TCLinked<CEntry> mp_Explicit; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:51: warning: 'mp_Explicit' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusiv{{.*}}
	DMibActorEntriesOf(mp_Others) NT::TCLinked<COther> mp_ExplicitAnnotated; // C
	DMibActorEntriesOf(mp_Pool) NT::TCLinked<CEntry, int> mp_Partial; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:56: warning: 'mp_Partial' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive{{.*}}
	DMibActorEntriesOf(mp_Pool) NT::TCOwning<CEntry, int> mp_PartialAnnotated; // C
	DMibActorEntriesOf(mp_Pool) NT::TCLinked<CEntry, long> mp_Primary; // C
	TCFuture<int> f_Explicit()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Explicit.f_GetFirst();
		co_await fg_Wait();
		co_return p->m_Value; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_ExplicitAnnotated()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		COther *p = mp_ExplicitAnnotated.f_GetFirst();
		co_await fg_Wait();
		co_return p->m_Value; // C
	}
	TCFuture<int> f_Partial()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Partial.f_GetFirst();
		co_await fg_Wait();
		co_return p->m_Value; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_PartialAnnotated()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_PartialAnnotated.f_GetFirst();
		co_await fg_Wait();
		co_return p->m_Value; // C
	}
};

// The class form of DMibKeepsGivenFunction: a callable given to a
// constructor of a class declared so is kept.
struct CF { TCFuture<int> operator()() const; };
template <class T> struct DMibKeepsGivenFunction TCKeep { template <class F> TCKeep(F) {} };
template <> struct TCKeep<int> { template <class F> TCKeep(F) {} };
template <> struct DMibKeepsGivenFunction TCKeep<long> { template <class F> TCKeep(F) {} };
template <class T> struct TCKeep<T *> { template <class F> TCKeep(F) {} };
template <class T> struct TCKeepPartial { template <class F> TCKeepPartial(F) {} };
template <class T> struct DMibKeepsGivenFunction TCKeepPartial<T *> { template <class F> TCKeepPartial(F) {} };
DMibKeepsGivenFunction void fg_Primary(CF _f) { TCKeep<char> Keep(_f); } // C
DMibKeepsGivenFunction void fg_Explicit(CF _f) { TCKeep<int> Keep(_f); } // W
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:67: warning: 'fg_Explicit' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
DMibKeepsGivenFunction void fg_ExplicitAnnotated(CF _f) { TCKeep<long> Keep(_f); } // C
DMibKeepsGivenFunction void fg_Partial(CF _f) { TCKeep<int *> Keep(_f); } // W
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:68: warning: 'fg_Partial' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
DMibKeepsGivenFunction void fg_PartialAnnotated(CF _f) { TCKeepPartial<int *> Keep(_f); } // C
DMibKeepsGivenFunction void fg_PrimaryPlain(CF _f) { TCKeepPartial<int> Keep(_f); } // W
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:78: warning: 'fg_PrimaryPlain' is declared to keep the callable it is given (DMibKeepsGivenFunction), b{{.*}}
