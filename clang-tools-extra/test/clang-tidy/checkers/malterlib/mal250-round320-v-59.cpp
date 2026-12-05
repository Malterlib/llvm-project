// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-59: an annotated parameter reassigned, judged by the value at each use. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Client = 0; CIntrusiveTestLink m_TestLink; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
	template <typename T> struct DMibIntrusiveCollection TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int) { return fg_ModelResult<T &>(*this); } void f_Insert(T const &); };
}
inline CEntry g_Foreign;
struct CState : CPhaseActor
{
	void f_X(DMibActorEntriesOf(mp_Pool) CEntry *_p)
	{
		mp_Free.f_InsertLast(_p); // C
		_p = mp_Pool.f_Get();
		mp_Free.f_InsertLast(_p); // C
	}
	void f_Foreign(DMibActorEntriesOf(mp_Pool) CEntry *_p)
	{
		_p = mp_Other.f_Get(); // W (the store into the annotated parameter is the boundary)
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_InsertLast(_p); // C (the parameter holds what its declaration says; the store is reported)
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Other;
	DMibActorEntriesOf(mp_Pool) NE::TCFree<CEntry> mp_Free;
};
