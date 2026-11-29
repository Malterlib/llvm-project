// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 355, entries-of finding 2: an iterator of an owner is recognised by
// structure, never by its class's name: the type its begin / end forms
// return, a class declared in it that can be dereferenced, and in a
// range-for the hidden iterator (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
struct CEntry { CIntrusiveTestLink m_Link; int m_Client = 0; };
struct CAnyIter { CEntry &operator*() const; CAnyIter &operator++(); bool operator!=(CAnyIter const &) const; };
namespace NR355I
{
	template <class T> struct TCList
	{
		struct CIter { T &operator*() const; CIter &operator++(); bool operator!=(CIter const &) const; };
		T &f_InsertLast();
		CIter begin();
		CIter end();
	};
	template <class T> struct TCOutside
	{
		T &f_InsertLast();
		CAnyIter begin();
		CAnyIter end();
	};
	template <class T> struct TCValList
	{
		struct CValIter { T operator*() const; CValIter &operator++(); bool operator!=(CValIter const &) const; };
		CValIter begin();
		CValIter end();
	};
}
struct CP : CPhaseActor
{
	void f_R()
	{
		for (CEntry &E : mp_Pool)
			m_pCur = &E; // C (reported by 8fe8fa338d25): a range-for over an owner whose iterator class isn't named so
		for (auto &&E : mp_Pool)
			m_pCur = &E; // C (reported by 8fe8fa338d25): the same, by a forwarding reference
		for (CEntry E : mp_Pool)
			m_pCur = &E; // W: a copy of the element
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		for (CEntry &E : mp_Outside)
			m_pCur2 = &E; // C (reported by 8fe8fa338d25): an iterator declared outside the owner, which its begin returns
		for (auto &&E : mp_ValPool)
			m_pVal = &E; // W: an iterator that gives by value
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pVal' is declared to point to an entry of 'mp_ValPool' (DMibActorEntriesOf), but what is given to it here m{{.*}}
	}
	DMibActorEntries(Destroy) NR355I::TCList<CEntry> mp_Pool;
	DMibActorEntries(Destroy) NR355I::TCOutside<CEntry> mp_Outside;
	DMibActorEntries(Destroy) NR355I::TCValList<CEntry> mp_ValPool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
	DMibActorEntriesOf(mp_Outside) CEntry *m_pCur2 = nullptr;
	DMibActorEntriesOf(mp_ValPool) CEntry *m_pVal = nullptr;
};
