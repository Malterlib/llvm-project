// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324, entries-of findings 2-5 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NR324
{
	template <typename T> struct TCPool
	{
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
	};
	template <typename T> struct DMibIntrusiveCollection TCList
	{
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		void f_InsertAfter(TCList &_OtherList, T *_pToInsertAfter);
		void f_InsertLast(T *_p);
		void f_Swap(TCList &_Other);
		void f_RemoveAll(int _Count);
		bool f_IsEmpty() const;
	};
}
struct CEntries : CPhaseActor
{
	// 2: splicing another whole list in isn't an insert of entries.
	void f_Splice(NR324::TCList<CEntry> &_OtherList)
	{
		CEntry *pAnchor = mp_Pool.f_GetFirst();
		mp_List.f_InsertAfter(_OtherList, pAnchor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_List.f_InsertAfter(mp_Other, pAnchor); // W for mp_Other only, given where it can be changed; for mp_List a collection on the same path annotated alike
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Other' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		mp_List.f_InsertLast(pAnchor); // C
		mp_List.f_RemoveAll(2); // C a number can't carry entries
	}
	// 3: nor is a removal by name given another collection.
	void f_SwapIn(NR324::TCList<CEntry> &_Foreign)
	{
		mp_List.f_Swap(_Foreign); // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_List.f_Swap(mp_Other); // W for mp_Other only, as above
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Other' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
	}
	// 4: the result form stated on a later declaration alone.
	CEntry *fp_Later();
	DMibActorEntries(Destroy) NR324::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR324::TCList<CEntry> mp_List;
	DMibActorEntriesOf(mp_Pool) NR324::TCList<CEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	void f_UseLater() { m_pCurrent = fp_Later(); } // W not credited
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' {{.*}}
};
DMibActorEntriesOf(mp_Pool) CEntry *CEntries::fp_Later() { return mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'fp_Later' is declared to give an entry (DMibActorEntriesOf) he{{.*}}
