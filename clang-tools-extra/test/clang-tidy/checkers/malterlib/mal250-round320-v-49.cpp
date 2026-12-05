// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-49: "same object" against the destination. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Client = 0; CIntrusiveTestLink m_TestLink; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast() { return fg_ModelResult<T &>(*this); } T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct DMibIntrusiveCollection TCFree { T *f_Pop(); void f_InsertLast(T *_p) {} };
	template <typename T> struct TCIndex { T &operator [] (int); T const &operator [] (int) const; T &f_Get(int); T const &f_Get(int) const; void f_Insert(T const &); };
}
inline CEntry g_Foreign;
struct CState : CPhaseActor
{
	void f_Share(CState &_Other, CState *_pOther)
	{
		_pOther->m_pCurrent = &mp_Pool.f_InsertLast(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		_pOther->mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		_Other.mp_Index[0] = &mp_Pool[0]; // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		_pOther->fp_Fill(mp_Free); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
		fp_Fill(_pOther->mp_Free); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
		m_pCurrent = &mp_Pool.f_InsertLast(); // C
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // C
		mp_Index[0] = &mp_Pool[0]; // C
	}
	template <typename T> void fp_Fill(T &&_List) { _List.f_InsertLast(&mp_Pool.f_InsertLast()); }
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NE::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NE::TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
