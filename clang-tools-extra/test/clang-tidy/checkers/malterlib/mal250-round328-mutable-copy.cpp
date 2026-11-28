// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, static-storage finding 1: a by-copy capture in a `mutable`
// lambda is an ordinary local of the lambda, not the annotated declaration it
// was copied from (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NR328 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CCopies : CPhaseActor
{
	auto f_Annotated(DMibStaticStorage CEntry const *_p)
	{
		return [this, _p]() mutable -> TCFuture<int>
			{
				_p = &mp_Entries[0];
				CEntry const *pUse = _p;
				co_await fg_Suspend();
				co_return pUse->m_Value; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pUse' refers into the data of the actor and is used after a su{{.*}}
			}
		;
	}
	auto f_Unannotated(CEntry const *_p)
	{
		return [this, _p]() mutable -> TCFuture<int>
			{
				_p = &mp_Entries[0];
				CEntry const *pUse = _p;
				co_await fg_Suspend();
				co_return pUse->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pUse' refers into the data of the actor and is used after a su{{.*}}
			}
		;
	}
	auto f_Local()
	{
		DMibStaticStorage CEntry const *pStatic = &g_Entry;
		return [this, pStatic]() mutable -> TCFuture<int>
			{
				pStatic = &mp_Entries[0];
				co_await fg_Suspend();
				co_return pStatic->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pStatic' refers into the data of the actor and is used after a su{{.*}}
			}
		;
	}
	auto f_NotMutable(DMibStaticStorage CEntry const *_p)
	{
		return [this, _p]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return _p->m_Value; // C the copy stands for what was captured
			}
		;
	}
	static inline CEntry g_Entry;
	NR328::TCVector<CEntry> mp_Entries;
};
