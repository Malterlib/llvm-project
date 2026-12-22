// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, entries-of findings 1 and 2 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
inline CEntry g_Foreign;
namespace NR329
{
	template <typename T> struct TCPool
	{
		struct CIterator
		{
			T &operator * () const;
			bool operator == (CIterator const &) const;
			CIterator &operator ++ ();
			void f_Change(T *_p);
			T *m_pEntry = nullptr;
		};
		CIterator f_Begin() { return fg_ModelResult<CIterator>(*this); }
		CIterator f_Begin() const;
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		template <typename K> T *f_Find(K const &_Key);
		template <typename K> T *f_Find(K const &_Key) const;
		void f_InsertLast(T *_p);
	};
}
struct CKey { int m_Key = 0; };
struct CPolymorphicKey { virtual ~CPolymorphicKey(); int m_Key = 0; };
struct CForeignKey : CKey { CEntry *m_pForeign = nullptr; };
using FVisit = void (*)(CEntry *&);
struct CConvertible { operator FVisit () const; };
struct CState : CPhaseActor
{
	// 1: of a class-typed local, only a closed list of reads keeps it judged
	// by its initializer.
	void f_Reads()
	{
		auto It = mp_Pool.f_Begin();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Begin' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		It.m_pEntry = &g_Foreign;
		mp_Free.f_InsertLast(&*It); // W (not reported by 7424ffa413ed) a data member written
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		auto It2 = mp_Pool.f_Begin();
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Begin' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void (NR329::TCPool<CEntry>::CIterator::*pChange)(CEntry *) = &NR329::TCPool<CEntry>::CIterator::f_Change;
		(It2.*pChange)(&g_Foreign);
		mp_Free.f_InsertLast(&*It2); // W (not reported by 7424ffa413ed) through a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		auto It3 = mp_Pool.f_Begin();
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Begin' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		auto It4 = It3;
		(void)(It3 == It4);
		mp_Free.f_InsertLast(&*It3); // C reads only
	}
	// 2: a key class, by the argument's own type too.
	void f_Keys()
	{
		mp_Free.f_InsertLast(mp_Free.f_Find(CKey{})); // C
		mp_Free.f_InsertLast(mp_Free.f_Find(CPolymorphicKey{})); // W (not reported by 7424ffa413ed) polymorphic
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		CForeignKey Foreign;
		mp_Free.f_InsertLast(mp_Free.f_Find(static_cast<CKey const &>(Foreign))); // W (not reported by 7424ffa413ed) the object given refers
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		mp_Free.f_InsertLast(mp_Free.f_Find(CConvertible{})); // W (not reported by 7424ffa413ed) a conversion to a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
	}
	DMibActorEntries(Destroy) NR329::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR329::TCFree<CEntry> mp_Free;
};
