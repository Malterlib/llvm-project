// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, entries-of finding 1 (replaces round 360's following): the
// pointer form of DMibActorEntriesOf is a misuse at the declaration,
// credited nowhere, on a collection whose class has a CONST member function
// or operator that gives a non-const slot (`T *&`, `T **`); nothing is
// followed. Real collections give `T *const &` from their const members
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
TCFuture<int> fg_Suspend();
namespace NR361S
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast(); };
	template <class E> struct TCIndex
	{
		using value_type = E *;
		E *&operator [] (int) const;
	};
	template <class E> struct TCShallow
	{
		using value_type = E *;
		E *&f_Get(int);
		E *&f_Shallow(int) const;
	};
	template <class E> struct TCGood
	{
		using value_type = E *;
		E *&operator [] (int);
		E *const &operator [] (int) const;
	};
}
struct CEntries : CPhaseActor
{
	DMibActorEntries(Destroy) NR361S::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR361S::TCIndex<CEntry> mp_Index; // W (not reported by 69332a8f6a53): a const operator [] gives a slot
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its class ha{{.*}}
	DMibActorEntriesOf(mp_Pool) NR361S::TCShallow<CEntry> mp_Shallow; // W (not reported by 69332a8f6a53): a const member function gives a slot
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Shallow' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its class {{.*}}
	DMibActorEntriesOf(mp_Pool) NR361S::TCGood<CEntry> mp_Good; // C: `T *const &` from the const member
	void f_Write()
	{
		mp_Index[0] = &g_Foreign; // C: the annotation is refused at the declaration, nothing is verified through it
		mp_Good[0] = &g_Foreign; // W control: the non-const accessor's slot, verified
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Good' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	}
	TCFuture<int> f_Read()
	{
		auto G = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index[0];
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 69332a8f6a53): not credited, as with the annotations off
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_ReadShallow()
	{
		auto G = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Shallow.f_Shallow(0);
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 69332a8f6a53): not credited
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_ReadGood()
	{
		auto G = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Good[0];
		co_await fg_Suspend();
		co_return p->m_Value; // C: credited, an entry of mp_Pool kept by its Destroy guard
	}
};
