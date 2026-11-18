// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-56: a default construction that stores a foreign pointer. (lines marked // W must warn, // C must stay clean)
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
	TCIdx() : m_pSlot(&g_Foreign) {}
	TCIdx(T *_p) : m_pSlot(_p) {}
	T *f_Get() const { return m_pSlot; }
	T *m_pSlot;
};
template <class T> struct TCEmpty
{
	using value_type = T *;
	T *f_Get() const { return m_pSlot; }
	T *m_pSlot = nullptr;
};
struct CState : CPhaseActor
{
	void f_Local()
	{
		DMibActorEntriesOf(mp_Pool) TCIdx<CEntry> Idx{}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'Idx' is declared to hold entries (DMibActorEntriesOf), but {{.*}}
		(void)Idx;
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCIdx<CEntry> mp_Index; // C (accepted: a default constructor the user provides makes it empty; its body isn't read)
	DMibActorEntriesOf(mp_Pool) TCIdx<CEntry> mp_Explicit{&g_Foreign}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Explicit' is declared to hold entries of 'mp_Pool' (DMib{{.*}}
	DMibActorEntriesOf(mp_Pool) TCEmpty<CEntry> mp_Empty; // C
};
