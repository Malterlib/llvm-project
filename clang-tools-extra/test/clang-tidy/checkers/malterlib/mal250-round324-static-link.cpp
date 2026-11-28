// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324: a member of a class declared DMibIntrusiveLink doesn't make a
// record able to carry what is borrowed from a DMibStaticStorage parameter,
// and an awaited call, also an actor call, is judged by what its future
// gives (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct DMibIntrusiveLink CDeclaredLink { CDeclaredLink *m_pNext = nullptr; CDeclaredLink *m_pPrev = nullptr; };
struct CPlainLink { CPlainLink *m_pNext = nullptr; CPlainLink *m_pPrev = nullptr; };
template <typename T> struct DMibIntrusiveLink TCDeclaredLink { T *m_pNext = nullptr; };
struct CLinked { int m_Value = 0; CDeclaredLink m_Link; TCDeclaredLink<CLinked> m_TreeLink; };
struct CPlainLinked { int m_Value = 0; CPlainLink m_Link; };
struct CHolder { int *m_pValue = nullptr; };
CLinked fg_Linked(CHolder const *_pHolder);
CPlainLinked fg_PlainLinked(CHolder const *_pHolder);
struct CCache { CLinked m_Linked; CPlainLinked m_Plain; };
CCache g_Cache;

TCFuture<int> fg_StoreLinked(DMibStaticStorage CHolder const *_pHolder) // C
{
	g_Cache.m_Linked = fg_Linked(_pHolder); // C only declared links refer
	co_return 0;
}
TCFuture<int> fg_StorePlainLinked(DMibStaticStorage CHolder const *_pHolder) // C
{
	g_Cache.m_Plain = fg_PlainLinked(_pHolder); // C (round 325: F, the type rule, as not annotated when not deeply static) the same link, not declared so
	co_return 0;
}

struct CEntry { int *m_pValue = nullptr; };
// An actor handle whose call gives what the member function's future gives.
namespace NR324
{
	template <typename t_CActor> struct TCActor
	{
		template <typename t_CResult, typename t_CClass, typename... tp_CArgs, typename... tp_CParams>
		TCFuture<t_CResult> operator () (TCFuture<t_CResult> (t_CClass::*)(tp_CArgs...), tp_CParams &&...) const;
	};
}
struct CBackend : CActor
{
	TCFuture<CEntry> fp_Get(CHolder const *_pHolder);
	TCFuture<CLinked> fp_GetLinked(CHolder const *_pHolder);
};
TCFuture<CEntry> fg_GetEntry(CHolder const *_pHolder);
struct CTransaction : CActor
{
	// An awaited actor call given the referent: borrowed when it can refer.
	TCFuture<int> f_Actor(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: TCFuture coroutine 'f_Actor' is a member function of actor '{{.*}}
	{
		CEntry Entry = co_await mp_Backend(&CBackend::fp_Get, _pHolder);
		co_await fg_Wait();
		co_return *Entry.m_pValue;
	}
	TCFuture<int> f_Awaited(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: TCFuture coroutine 'f_Awaited' is a member function of actor{{.*}}
	{
		CEntry Entry = co_await fg_GetEntry(_pHolder);
		co_await fg_Wait();
		co_return *Entry.m_pValue;
	}
	TCFuture<int> f_ActorLinked(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'f_ActorLinked' is a member function of a{{.*}}
	{
		CLinked Linked = co_await mp_Backend(&CBackend::fp_GetLinked, _pHolder);
		co_await fg_Wait();
		mp_Linked = Linked; // C
		co_return Linked.m_Value;
	}
	TCFuture<int> f_AfterResume(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) obtained where it resumes, used before any later suspension
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'f_AfterResume' is a member function of a{{.*}}
	{
		CEntry Entry = co_await mp_Backend(&CBackend::fp_Get, _pHolder);
		co_return *Entry.m_pValue;
	}
	TCFuture<int> f_LocalFuture(DMibStaticStorage CHolder const *_pHolder) // W a future held in a local, awaited later
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'f_LocalFuture' is a member function of a{{.*}}
	{
		auto Future = mp_Backend(&CBackend::fp_Get, _pHolder);
		CEntry Entry = co_await NMib::fg_Move(Future);
		co_await fg_Wait();
		co_return *Entry.m_pValue;
	}
	NR324::TCActor<CBackend> mp_Backend;
	CLinked mp_Linked;
};
