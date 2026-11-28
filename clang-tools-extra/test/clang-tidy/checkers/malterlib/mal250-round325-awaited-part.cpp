// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, stable finding 3, moot in round 326: DMibReturnsPart(Member) on
// a coroutine is a misuse, reported at the declaration by actor-phase
// (mal250-round326-coroutine-results.cpp) and credited nowhere; the awaited
// result is what an unannotated coroutine gives (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NR325 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T *m_pData; }; }
struct CAwaited : CPhaseActor
{
	DMibReturnsPart(mp_Mutable) CEntry const *f_Mutable() const;
	DMibReturnsPart(mp_Mutable) TCFuture<CEntry const *> f_AsyncMutable();
	DMibReturnsPart(mp_Destroyed) CEntry const *f_Destroyed() const;
	DMibReturnsPart(mp_Destroyed) TCFuture<CEntry const *> f_AsyncDestroyed();
	DMibReturnsPart(mp_Fixed) TCFuture<CEntry const *> f_AsyncFixed();
	TCFuture<int> f_Sync()
	{
		CEntry const *p = f_Mutable();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Async()
	{
		CEntry const *p = co_await f_AsyncMutable();
		co_await fg_Suspend();
		co_return p->m_Value; // C (round 326: a result annotation on a coroutine is a misuse, credited nowhere) (not reported by 089697b9a0c8)
	}
	TCFuture<int> f_SyncDestroyed()
	{
		CEntry const *p = f_Destroyed();
		co_await fg_Suspend();
		co_return p->m_Value; // W no guard
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_UseAsyncDestroyed()
	{
		CEntry const *p = co_await f_AsyncDestroyed();
		co_await fg_Suspend();
		co_return p->m_Value; // C (round 326: a result annotation on a coroutine is a misuse, credited nowhere) (not reported by 089697b9a0c8) no guard
	}
	TCFuture<int> f_UseAsyncFixed()
	{
		CEntry const *p = co_await f_AsyncFixed();
		co_await fg_Suspend();
		co_return p->m_Value; // C the actor's own member that never changes
	}
	NR325::TCVector<CEntry> mp_Mutable;
	DMibActorEntries(Destroy) NR325::TCVector<CEntry> mp_Destroyed;
	DMibSetInConstructor NR325::TCVector<CEntry> mp_Fixed;
};
