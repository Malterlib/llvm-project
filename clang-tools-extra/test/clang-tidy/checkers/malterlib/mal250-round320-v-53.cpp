// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-53: a slot written through a pair element of a map of entry pointers. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T const &operator [] (int) const; T &f_Get(int); T const &f_Get(int) const; void f_Insert(T const &); };
}
inline CEntry g_Foreign;
template <typename K, typename V> struct TCPair { K first; V second; };
template <typename t_CKey, typename t_CValue> struct TCPtrMap
{
	TCPair<t_CKey, t_CValue> &f_GetPair(t_CKey);
	TCPair<t_CKey, t_CValue> *f_FindPair(t_CKey);
	t_CValue &operator [] (t_CKey);
};
struct CState : CPhaseActor
{
	void f_X()
	{
		CEntry Local;
		mp_Index.f_GetPair(0).second = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.f_FindPair(0)->second = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index[0] = &Local; // W (a map's operator [] has no const twin: it can make an entry of its own)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:17: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it he{{.*}}
		mp_Index[1] = &mp_Pool[0]; // W (a map's operator [] has no const twin: it can make an entry of its own)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.f_GetPair(2).second = &mp_Pool[0]; // W (intended: a pair slot is not a listed form)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPtrMap<int, CEntry *> mp_Index;
};
