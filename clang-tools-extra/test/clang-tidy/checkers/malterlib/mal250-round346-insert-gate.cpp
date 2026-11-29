// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 346, entries-of findings 1 and 2: a call on an annotated collection
// is an insert only by a parameter declared a pointer or reference to the
// element type itself; an argument related to the element type by
// inheritance given to a parameter of another type must be a proven entry
// but doesn't make the call an insert, which must pass the gate on its own.
// One routine judges what is given to an annotated collection, a call's
// arguments, a constructor's and brace fields, whatever the parameter's
// spelling (lines marked // W must warn in one of the checks, // C must
// stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlainBase { int m_Base = 0; };
struct CEntry : CPlainBase { int m_Value = 0; };
namespace NR346
{
	template <typename T> struct TCIndex
	{
		using value_type = T;
		TCIndex();
		TCIndex(CPlainBase *_pFirst);
		T &f_Get(int _Index);
		T const &f_Get(int _Index) const;
		void f_AddCopyOf(CPlainBase const &_Proto);
		void f_AddCopyOfEntry(CEntry const &_Proto);
		void f_Insert(CEntry *_p);
		void f_InsertBase(CPlainBase *_p);
		void f_InsertBaseRef(CPlainBase *const &_p);
		void f_InsertBoth(CEntry *_p, CPlainBase *_pAnchor);
		void f_Make(int _Count);
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify()
	{
		CEntry *pEntry = mp_Pool.f_GetFirst();
		mp_Index.f_AddCopyOf(*pEntry); // W (not reported by e2f688c08a3c): not an insert, a base reference
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		CPlainBase &rBase = *pEntry;
		mp_Index.f_AddCopyOf(rBase); // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		mp_Index.f_AddCopyOfEntry(*pEntry); // C an insert, a reference to the element type
		mp_Index.f_Insert(pEntry); // C
		mp_Index.f_InsertBase(pEntry); // W (not reported by e2f688c08a3c): a proven entry as a base pointer, no insert
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		mp_Index.f_InsertBaseRef(pEntry); // W not an insert either (reported by e2f688c08a3c as unproven too)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		mp_Index.f_InsertBoth(pEntry, pEntry); // C an insert by its first parameter, the second a proven entry
		mp_Index.f_Make(1); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed o{{.*}}
		mp_Index = NR346::TCIndex<CEntry *>(pEntry); // C (reported by e2f688c08a3c): a proven entry given to the constructor as a base pointer
		mp_Index = NR346::TCIndex<CEntry *>(&g_Foreign); // W a foreign one
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is give{{.*}}
	}
	TCFuture<int> f_Use()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_Get(0);
		co_await fg_Suspend();
		co_return p->m_Value; // C credited, what is reported above aside
	}
	TCFuture<int> f_Unguarded()
	{
		CEntry *p = mp_Index.f_Get(0);
		co_await fg_Suspend();
		co_return p->m_Value; // W no guard
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entr{{.*}}
	}
	inline static CEntry g_Foreign;
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR346::TCIndex<CEntry *> mp_Index;
};
