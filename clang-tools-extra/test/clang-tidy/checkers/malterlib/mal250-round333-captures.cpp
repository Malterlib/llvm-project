// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, entries-of finding 1: a plain capture of a DMibActorEntriesOf
// parameter by a coroutine lambda is a tracked lookup in that lambda, as
// the init-capture form (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
namespace NR333 { template <typename T> struct TCLinkedList { T &f_InsertLast(); T *f_GetFirst(); }; }
struct CBackend : CPhaseActor
{
	auto f_Init(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		return [this, p = _pEntry]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'p' refers into the data of the actor and is used after{{.*}}
			};
	}
	auto f_Plain(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		return [this, _pEntry]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return _pEntry->m_Value; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pEntry' refers into the data of the actor and is used after{{.*}}
			};
	}
	TCFuture<int> f_InPlace(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		co_return co_await [_pEntry]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return _pEntry->m_Value; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pEntry' refers into the data of the actor and is used after{{.*}}
			}();
	}
	TCFuture<int> f_InPlaceByReference(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		co_return co_await [&]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return _pEntry->m_Value; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pEntry' refers into the data of the actor and is used after{{.*}}
			}();
	}
	auto f_Stored(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		auto fRun = [=]() -> TCFuture<int>
			{
				co_await fg_Connect();
				co_return _pEntry->m_Value; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pEntry' refers into the data of the actor and is used after{{.*}}
			};
		return fRun;
	}
	auto f_Guarded(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry)
	{
		return [this, _pEntry]() -> TCFuture<int>
			{
				auto CheckDestroy = co_await f_CheckDestroyedOnResume();
				co_await fg_Connect();
				co_return _pEntry->m_Value; // C
			};
	}
	DMibActorEntries(Destroy) NR333::TCLinkedList<CEntry> mp_Pool;
};
