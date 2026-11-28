// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 327, static-storage findings 2 and 3 and entries-of findings 1-3
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
struct CCopyEntry { int m_Value = 0; };
inline CEntry g_Foreign;
inline int g_Static = 0;
namespace NR327
{
	template <typename T> struct TCPool
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); };
		T &f_InsertLast();
		CIterator f_GetIterator();
		CIterator f_GetIterator() const;
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		// Each with a const twin, an accessor's shape.
		template <typename F> void f_Visit(F &&_fVisit);
		template <typename F> void f_Visit(F &&_fVisit) const;
		void f_VisitPointer(void (*_fVisit)(T *&));
		void f_VisitPointer(void (*_fVisit)(T *&)) const;
		void f_Reserve(int _n);
		void f_Reserve(int _n) const;
		void f_InsertLast(T *_p);
	};
	// An owning container on no owner list, of the intrusive form.
	template <typename T> struct TCCopies
	{
		void f_InsertCopy(T const &_Value);
	};
}
struct CVisitor { void operator ()(CEntry *&_p) const; };
void fg_Visit(CEntry *&_p);
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };
DMibStaticStorage TCFuture<int const *> fg_CoStatic();
struct CState : CPhaseActor
{
	// Entries 1: a callable given to a call on an annotated collection.
	void f_Callables()
	{
		mp_Free.f_Visit([](CEntry *&_p) { _p = &g_Foreign; }); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_Visit(CVisitor()); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_VisitPointer(&fg_Visit); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_Reserve(4); // C a number
	}
	// Entries 3: an iterator in a tracked local of an accessor's.
	void f_Iterator()
	{
		auto It = mp_Pool.f_GetIterator();
		m_pCurrent = &*It; // C (reported by e4550d16414b)
	}
	// Static 2: an assignment through a by-value binding of a member declared
	// DMibStaticStorage is verified.
	void f_Binding(CHolder const &_Holder)
	{
		int Local = 0;
		auto [p] = _Holder;
		p = &Local; // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_p' is declared to point to what has static storage duration{{.*}}
		p = &g_Static; // C
	}
	// Static 3: the awaited result of a coroutine declared DMibStaticStorage.
	TCFuture<int> f_Awaited()
	{
		m_pStatic = co_await fg_CoStatic(); // C (reported by e4550d16414b)
		co_return 0;
	}
	DMibStaticStorage int const *m_pStatic = nullptr;
	DMibActorEntries(Destroy) NR327::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR327::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
// Entries 2: the intrusive form only of a collection declared DMibIntrusiveCollection (round 336).
struct CCopies : CPhaseActor
{
	DMibActorEntries(Destroy) NR327::TCPool<CCopyEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR327::TCCopies<CCopyEntry> mp_Copies; // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_Copies' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive collection, but its class isn't declared DMibIntrusiveCollection{{.*}}
};
