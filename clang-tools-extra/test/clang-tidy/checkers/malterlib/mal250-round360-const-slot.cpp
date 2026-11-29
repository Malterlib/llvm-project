// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, entries-of finding 1, REPLACED in round 361: a collection whose
// class has a const member function that gives a SLOT (`T *&`) is refused
// for the pointer form of DMibActorEntriesOf at the declaration (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast(); };
	template <class E> struct TCIndex
	{
		using value_type = E *;
		E *&f_Get(int);
		E *&f_Shallow(int) const;
		E *f_Peek(int) const;
	};
}
struct CEntries : CPhaseActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCIndex<CEntry> mp_Index; // W (round 361): `E *&f_Shallow(int) const` gives a slot
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its class ha{{.*}}
	void f_Write()
	{
		mp_Index.f_Get(0) = &g_Foreign; // C (round 361: the annotation is refused at the declaration, a const member gives a slot; nothing is verified through it)
		mp_Index.f_Shallow(0) = &g_Foreign; // C (round 361: the annotation is refused at the declaration, a const member gives a slot; nothing is verified through it)
		CEntry *&r = mp_Index.f_Shallow(1); // C (round 361: the annotation is refused at the declaration, a const member gives a slot; nothing is verified through it)
		r = &g_Foreign;
		(void)mp_Index.f_Peek(0); // C: a const accessor that gives `T *` by value
	}
	TCFuture<int> f_Read()
	{
		auto G = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_Shallow(0);
		co_await fg_Suspend();
		co_return p->m_Value;
	}
};
