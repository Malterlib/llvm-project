// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 341, entries-of findings 1-4: the "empty collection" axiom applies
// to the annotated collection's own type only; an argument whose own type is
// the element type or derived from it IS an element, whatever the
// parameter's type; DMibActorEntriesOf on a local is a misuse; an entry
// reached by iterating an annotated collection is verified by list B but not
// credited by coroutine-actor-reference (a stated limit, fails closed)
// (lines marked // W must warn in one of the two checks, // C must stay
// clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CPlainBase { int m_Base = 0; };
struct CEntry : CPlainBase { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
struct CBatch { CBatch() : m_pExtra(&g_Foreign) {} CEntry *m_pExtra; };
namespace NB
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T const *f_GetFirst() const; };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		using value_type = T;
		T *f_Pop();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		void f_InsertLast(T *_p);
		void f_InsertWith(T *_p, CBatch const &_Batch);
		void f_InsertLastBase(T *_p, CPlainBase &_Base);
		void f_RemoveBase(CPlainBase &_Base);
		void f_Replace(TCFree const &_Other);
		T *begin();
		T *end();
		T const *begin() const;
		T const *end() const;
	};
	template <typename T> struct TCIndex
	{
		using value_type = T;
		T &f_Get(int);
		T const &f_Get(int) const;
		T *begin();
		T *end();
		T const *begin() const;
		T const *end() const;
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify()
	{
		CEntry *pEntry = mp_Pool.f_GetFirst();
		mp_Free.f_InsertWith(pEntry, CBatch()); // W (not reported by aecc98026695) not the collection's own type
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:32: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_InsertWith(pEntry, CBatch{}); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:32: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_Replace(NB::TCFree<CEntry>()); // C its own type, empty
		mp_Free.f_InsertLastBase(pEntry, g_Foreign); // W (not reported by aecc98026695) an element as a base
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:36: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_RemoveBase(g_Foreign); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_RemoveBase(*pEntry); // C a proven entry as a base
		DMibActorEntriesOf(mp_Pool) CEntry *pLocal = mp_Pool.f_GetFirst(); // W a misuse on a local
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: 'pLocal' is declared to hold entries (DMibActorEntriesOf), but only a member, a parameter {{.*}}
		(void)pLocal;
	}
	// The stated limit of the credit: what iterating gives is verified, not
	// credited, and so reported after a suspension.
	TCFuture<int> f_Index()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		for (CEntry *p : mp_Index)
		{
			co_await fg_Suspend();
			co_return p->m_Value; // W the stated limit: an element of iterating isn't credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
		}
		co_return 0;
	}
	TCFuture<int> f_Begin()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = *static_cast<NB::TCIndex<CEntry *> const &>(mp_Index).begin();
		co_await fg_Suspend();
		co_return p->m_Value; // W the stated limit (an iterator dereferenced, also of a pointer-to-slot begin())
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Free()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		for (CEntry &Entry : mp_Free)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
		{
			co_await fg_Suspend();
			co_return Entry.m_Value; // W (round 352): iterating isn't credited, in every collection form; list B reports the loop above
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'Entry' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
		}
		co_return 0;
	}
	TCFuture<int> f_Accessor()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_GetFirst();
		co_await fg_Suspend();
		co_return p->m_Value; // C an accessor's result is credited
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NB::TCIndex<CEntry *> mp_Index;
};
