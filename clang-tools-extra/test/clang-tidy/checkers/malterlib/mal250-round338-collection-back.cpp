// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 338, entries-of finding 1: a call on an annotated collection whose
// result is a non-const reference or pointer to the collection's own type
// gives the collection back (operator=, compound assignment, a fluent member
// function): the result is judged as a use of the collection (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
namespace NB
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		TCFree &f_Push(T *_p);
		TCFree *f_PushPointer(T *_p);
		TCFree &operator += (T *_p);
	};
	template <typename T> struct TCIndex
	{
		using value_type = T;
		T &f_Get(int);
		T const &f_Get(int) const;
	};
}
void fg_Fill(NB::TCFree<CEntry> &_Free);
void fg_Read(NB::TCFree<CEntry> const &_Free);
struct CApp : CPhaseActor
{
	NB::TCFree<CEntry> &fp_Ref() { return mp_Free = {}; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	void f_Assign()
	{
		(mp_Free = {}).f_InsertLast(&g_Foreign); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		auto &rFree = (mp_Free = {}); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
		rFree.f_InsertLast(&g_Foreign);
		NB::TCFree<CEntry> *pFree = &(mp_Free = {}); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
		pFree->f_InsertLast(&g_Foreign);
		fg_Fill(mp_Free = {}); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
		(mp_Index = {}).f_Get(0) = &g_Foreign; // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is give{{.*}}
		mp_Free.f_InsertLast(&g_Foreign); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Index.f_Get(0) = &g_Foreign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is give{{.*}}
	}
	void f_Fluent()
	{
		mp_Free.f_Push(mp_Pool.f_GetFirst()).f_InsertLast(&g_Foreign); // W (4ee9b306f758 reported every fluent call)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_Push(mp_Pool.f_GetFirst()).f_InsertLast(mp_Pool.f_GetFirst()); // C (reported by 4ee9b306f758)
		mp_Free.f_PushPointer(mp_Pool.f_GetFirst())->f_InsertLast(&g_Foreign); // W (4ee9b306f758 reported every fluent call)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		(mp_Free += mp_Pool.f_GetFirst()).f_InsertLast(&g_Foreign); // W (4ee9b306f758 reported every fluent call)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		fg_Read(mp_Free.f_Push(mp_Pool.f_GetFirst())); // C (reported by 4ee9b306f758)
		mp_Free = {}; // C
		fg_Fill(mp_Free.f_Push(mp_Pool.f_GetFirst())); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NB::TCIndex<CEntry *> mp_Index;
};
