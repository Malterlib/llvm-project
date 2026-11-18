// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-60: a typed local slot alias, classified by its uses like auto &. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int); void f_Insert(T const &); };
}
inline CEntry g_Foreign;
int g_Int;
struct CState : CPhaseActor
{
	void f_Entries(CEntry *_pForeign)
	{
		CEntry *&Slot = mp_Index[0]; // C
		Slot = mp_Pool.f_Get(); // C
		auto &AutoSlot = mp_Index[1]; // C
		AutoSlot = mp_Pool.f_Get(); // C
	}
	void f_EntriesBad(CEntry *_pForeign)
	{
		auto &AutoBad = mp_Index[3];
		AutoBad = _pForeign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	void f_Static(DMibStaticStorage int *_pAnnotated, int *_pForeign)
	{
		int *&Alias = _pAnnotated; // C
		Alias = &g_Int; // C
		int **ppAlias = &_pAnnotated; // C
		*ppAlias = &g_Int; // C
		auto &AutoAlias = _pAnnotated; // C
		AutoAlias = &g_Int; // C
	}
	void f_StaticBad(DMibStaticStorage int *_pAnnotated, int *_pForeign)
	{
		auto &AutoBad = _pAnnotated;
		AutoBad = _pForeign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NE::TCIndex<CEntry *> mp_Index;
};
