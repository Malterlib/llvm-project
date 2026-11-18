// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-58: a by-value entry pointer argument; a map key of type T *. (lines marked // W must warn, // C must stay clean)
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
template <class T> struct TCPush { using value_type = T *; void f_Push(T *_p); void f_PushRef(T *const &_p); };
template <class K, class V> struct TCPtrMap { void f_Put(K const &_Key, V const &_Value); };
struct CState : CPhaseActor
{
	void f_X(CEntry *_pForeign)
	{
		CEntry ExternalKey;
		mp_Index.f_Push(mp_Pool.f_Get()); // C
		mp_Index.f_PushRef(mp_Pool.f_Get()); // C
		mp_Index.f_Push(_pForeign); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.f_PushRef(_pForeign); // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Map.f_Put(&ExternalKey, mp_Pool.f_Get()); // W (intended: a key the map holds is taken from it as an entry too; key it by an entry, or by something else)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Map' is declared to hold entries of 'mp_Pool' (DMibActor{{.*}}
		mp_Map.f_Put(mp_Pool.f_Get(), &ExternalKey); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Map' is declared to hold entries of 'mp_Pool' (DMibActor{{.*}}
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPush<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) TCPtrMap<CEntry *, CEntry *> mp_Map; // W (round 321, D03: its template's parameters don't tell a key from a value)
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Map' is declared to hold entries of 'mp_Pool' (DMibActor{{.*}}
};
