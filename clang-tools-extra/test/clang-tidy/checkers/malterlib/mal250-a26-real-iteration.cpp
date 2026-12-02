// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 26, item 3: a range-for over a pointer-form collection of the
// real framework, iterated through a free begin / end. The free begin / end
// given the collection is no view of it leaving; it is judged as a member
// begin / end is (the loop variable must hold by value what it stores).
// TCVector's (a pointer into its data, Inputs/malterlib-actor-phase.h as
// Malterlib_Core_Misc.h has it) gives entries; TCMap's (`begin(&&)` giving
// `f_GetIterator()`, an iterator that can remove the entry it is at, and an
// end sentinel) doesn't, as the old engine has it.
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; };
template <typename T> struct TCPool { T *f_GetFirst(); };
namespace NReal
{
	struct CIteratorEndSentinel
	{
		template <typename tf_CIterator>
		friend bool operator == (tf_CIterator &_Iterator, CIteratorEndSentinel const &);
	};
	template <typename t_CKey, typename t_CValue> struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		struct CIterator { explicit operator bool () const; t_CValue &operator * () const; void operator ++ (); };
		CIterator f_GetIterator();
		t_CValue *f_FindEqual(t_CKey const &_Key);
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
	};
	template <typename tf_CContainer>
	auto begin(tf_CContainer &&_Container) -> decltype(_Container.f_GetIterator());
	template <typename tf_CContainer>
	CIteratorEndSentinel end(tf_CContainer &&_Container);
}

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NMib::NContainer::TCVector<CEntry *> mp_Ordered;
	DMibActorEntriesOf(mp_Pool) NReal::TCMap<int, CEntry *> mp_ByKey;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f(CEntry *_p)
	{
		for (CEntry *p : mp_Ordered) // C
			mp_pCur = p; // C
		for (auto *p : mp_Ordered) // C
			(void)p;
		for (CEntry *p : mp_Ordered)
		{
			p = _p;
			mp_pCur = p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may no{{.*}}
		}
		for (CEntry *p : mp_ByKey) // C
			mp_pCur = p; // C (the old engine reports it, and so does the new one)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may no{{.*}}
	}
};
