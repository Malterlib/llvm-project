// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-60: a typed local slot alias, classified by its uses like auto &. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int) { return fg_ModelResult<T &>(*this); } void f_Insert(T const &); };
}
inline CEntry g_Foreign;
int g_Int;
struct CState : CPhaseActor
{
	void f_Entries(CEntry *_pForeign)
	{
		CEntry *&Slot = mp_Index[0]; // W (round 321 rewrite: B: a slot reference may only be loaded at once)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		Slot = mp_Pool.f_Get(); // C
		auto &AutoSlot = mp_Index[1]; // W (round 321 rewrite: B: a slot reference may only be loaded at once)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		AutoSlot = mp_Pool.f_Get(); // C
	}
	void f_EntriesBad(CEntry *_pForeign)
	{
		auto &AutoBad = mp_Index[3];
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		AutoBad = _pForeign; // C (round 321 rewrite: reported where the slot reference is bound, above)
	}
	void f_Static(DMibStaticStorage int *_pAnnotated, int *_pForeign)
	{
		int *&Alias = _pAnnotated; // W (round 321 rewrite: B: a non-const reference to an annotated slot stored)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
		Alias = &g_Int; // C
		int **ppAlias = &_pAnnotated; // W (round 321 rewrite: B: a pointer to an annotated slot stored)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
		*ppAlias = &g_Int; // C
		auto &AutoAlias = _pAnnotated; // W (round 321 rewrite: B: a non-const reference to an annotated slot stored)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
		AutoAlias = &g_Int; // C
	}
	void f_StaticBad(DMibStaticStorage int *_pAnnotated, int *_pForeign)
	{
		auto &AutoBad = _pAnnotated;
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
		AutoBad = _pForeign; // C (round 321 rewrite: reported where the slot reference is bound, above)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_pAnnotated' is declared to point to what has static storage duration (DMibStaticStorage), but what{{.*}}
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NE::TCIndex<CEntry *> mp_Index;
};
