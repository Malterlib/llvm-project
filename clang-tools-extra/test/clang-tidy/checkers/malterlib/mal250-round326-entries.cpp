// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Round 326, entries-of findings 1-6 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct DMibIntrusiveLink CLink { void f_LinkAfter(CLink *_pOther); };
struct CEntry { int m_Value = 0; CLink m_Link; };
inline CEntry g_Foreign;
namespace NR326
{
	template <typename T> struct TCPool { T &f_InsertLast() { return fg_ModelResult<T &>(*this); } T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		explicit TCFree(int _nReserve);
		explicit TCFree(T *_pFirst, int _nReserve = 0);
		void f_InsertLast(T *_p) {}
		T *f_Pop();
	};
	// Iterating gives a proxy by value.
	template <typename T> struct DMibIntrusiveCollection TCIndex
	{
		struct CProxy { CProxy &operator = (T *_p); };
		struct CIterator { CProxy operator * () const; bool operator != (CIterator const &) const; CIterator &operator ++ (); };
		CIterator begin();
		CIterator end();
		void f_Insert(T *_p);
	};
	template <typename T> struct DMibIntrusiveCollection TCPointers
	{
		T **begin();
		T **end();
		void f_Insert(T *_p);
	};
}
struct CState
{
	CState() = default;
	CState(CState const &_Other) {}
	CState &operator = (CState const &) = delete;
	explicit CState(DMibActorEntriesOf(mp_Pool) CEntry *_pFirst);
	// 1: `this` in a lambda that captures `*this` is the copy.
	void f_Copy()
	{
		CState *pSelf = this;
		[*this, pSelf]() mutable { pSelf->mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); }(); // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
// (Assignment 76, F1: the closure, written in the holder's own class, keeps the object the member function was called on,
// its caller's: no hand-out at the capture (the rows' :11 before); its body is judged in it: the :58 report.)
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // C
	}
	// 3: a construction given a number, or given a defaulted argument.
	void f_Construct()
	{
		mp_Free = NR326::TCFree<CEntry>(5); // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = NR326::TCFree<CEntry>(mp_Pool.f_GetFirst()); // W a defaulted argument used
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = NR326::TCFree<CEntry>(mp_Pool.f_GetFirst(), 2); // W a number
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = NR326::TCFree<CEntry>(); // C empty
	}
	// 5: a range-for only by value of the stored type.
	void f_Loops()
	{
		for (auto Proxy : mp_Index) // W (not reported by 6d2991ef8181) a proxy by value
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
			Proxy = &g_Foreign;
		for (CEntry *pEntry : mp_Pointers) // C the stored pointer
			(void)pEntry;
	}
	// 6: a stated limit: linking through a link member directly is not
	// followed.
	void f_Link()
	{
		CEntry *pInFree = mp_Free.f_Pop();
		g_Foreign.m_Link.f_LinkAfter(&pInFree->m_Link); // C (limit)
	}
	DMibActorEntries(Destroy) NR326::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR326::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NR326::TCIndex<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) NR326::TCPointers<CEntry> mp_Pointers;
};
// 4: a constructor reached through `using Base::Base` is the base's.
struct CDerived : CState
{
	using CState::CState;
};
struct CHolds : CPhaseActor
{
	CHolds() : mp_State(&g_Foreign) {} // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_pFirst' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	CDerived mp_State;
};
// 2: every declared copy and move operation of the class rule.
struct CTwo
{
	CTwo() = default;
	CTwo(CTwo const &) = delete;
	CTwo(CTwo &) = default; // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'CTwo' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy constructor has no body{{.*}}
	CTwo(CTwo &&) = delete;
	CTwo &operator = (CTwo const &) = delete;
	CTwo &operator = (CTwo &) = default; // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CTwo' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy assignment has no body{{.*}}
	CTwo &operator = (CTwo &&) = delete;
	DMibActorEntries(Destroy) NR326::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
// 4 for DMibStaticStorage, and no report at the using line.
struct CStaticBase
{
	explicit CStaticBase(DMibStaticStorage CEntry const *_pStatic);
};
struct CStaticDerived : CStaticBase
{
	using CStaticBase::CStaticBase; // C
};
void fg_MakeStatic()
{
	CEntry Local;
	CStaticDerived Made(&Local); // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_pStatic' is declared to point to what has static storage{{.*}}
	CStaticDerived Static(&g_Foreign); // C
}
// 1, probed for lists A and E: `this` of a `[*this]` lambda is never taken
// for the body's object.
namespace NR326 { template <typename T> struct TCArray { T &operator [] (int); T const &operator [] (int) const; }; }
struct CCopied
{
	void f_Write()
	{
		[*this]() mutable { mp_Fixed[0] = 1; }(); // W a change of a member declared so, of the copy
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Fixed' is declared to change only while its object is mad{{.*}}
	}
	DMibReturnsPart() int const *f_Part() const
	{
		return [*this]() { return &mp_Fixed[0]; }(); // W not a part of the object it is called on
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Part' is declared to return a part of what it is given (D{{.*}}
	}
	DMibSetInConstructor NR326::TCArray<int> mp_Fixed;
};
