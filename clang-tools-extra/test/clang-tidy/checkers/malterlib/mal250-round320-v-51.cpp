// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-51: a source or receiver through an alias or a conditional. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Client = 0; CIntrusiveTestLink m_TestLink; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast() { return fg_ModelResult<T &>(*this); } T *f_GetFirst(); T *f_Get() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
	template <typename T> struct DMibIntrusiveCollection TCFree { T *f_Pop(); void f_InsertLast(T *_p) {} };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int) { return fg_ModelResult<T &>(*this); } void f_Insert(T const &); };
}
inline CEntry g_Foreign;
struct CState : CPhaseActor
{
	void f_Alias(bool _b)
	{
		(*this).fp_Release(&mp_Pool.f_InsertLast()); // C
		auto &Self = *this;
		Self.fp_Release(&mp_Pool.f_InsertLast()); // C
		auto &Pool = mp_Pool;
		fp_Release(Pool.f_Get()); // C
		fp_Release((_b ? mp_F1 : mp_F2).f_Pop()); // W (round 321 rewrite: limits: a conditional is on no object path)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo{{.*}}
		fp_Release(_b ? mp_F1.f_Pop() : mp_F2.f_Pop()); // C
		fp_Release((_b ? mp_F1 : mp_Other).f_Pop()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo{{.*}}
	}
	void fp_Release(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NE::TCFree<CEntry> mp_F1;
	DMibActorEntriesOf(mp_Pool) NE::TCFree<CEntry> mp_F2;
	NE::TCFree<CEntry> mp_Other;
};
