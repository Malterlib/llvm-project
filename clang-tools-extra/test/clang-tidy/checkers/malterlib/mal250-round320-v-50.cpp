// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-50: the same object through another receiver. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
struct CEntry { int m_Client = 0; CIntrusiveTestLink m_TestLink; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct DMibIntrusiveCollection TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int); void f_Insert(T const &); };
}
inline CEntry g_Foreign;
struct CState : CPhaseActor
{
	void f_Same(CState &_Other)
	{
		_Other.m_pCurrent = &_Other.mp_Pool[0]; // W (round 321 rewrite: limits: a parameter is not an object path)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		_Other.f_Take(&_Other.mp_Pool[0]); // W (round 321 rewrite: limits: a parameter is not an object path)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo{{.*}}
		_Other.mp_Free.f_InsertLast(&_Other.mp_Pool[0]); // W (round 321 rewrite: limits: a parameter is not an object path)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		_Other.m_pCurrent = &mp_Pool[0]; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}
	void f_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NE::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
