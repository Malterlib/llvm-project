// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-55: a write to a mutable slot of an annotated collection. (lines marked // W must warn, // C must stay clean)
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
template <class T> struct TCIdx
{
	using value_type = T *;
	T *f_Front() const { return m_pSlot; }
	mutable T *m_pSlot = nullptr;
	T *m_pPlain = nullptr;
};
struct CState : CPhaseActor
{
	void f_X(CEntry *_pForeign)
	{
		mp_Index.m_pSlot = _pForeign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.m_pPlain = _pForeign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	void f_Const(CEntry *_pForeign) const
	{
		mp_Index.m_pSlot = _pForeign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCIdx<CEntry> mp_Index;
};
