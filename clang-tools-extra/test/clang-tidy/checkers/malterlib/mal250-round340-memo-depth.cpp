// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 340, static-storage finding 3: a memoized walk restarts at depth 0
// (TCCycleMemo), also for a local reference not followed to a slot, so one
// result doesn't depend on the order of the uses (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_QueryID; };
static constexpr CDescription gc_A{1};
struct CTest : CActor
{
	TCFuture<int> f_Deep()
	{
		CDescription const &r = gc_A;
		CDescription const *pUse = &r;
		CDescription const *pDeep = true ? (true ? (true ? &r : pUse) : pUse) : pUse;
		co_await fg_Suspend();
		co_return pDeep->m_QueryID + pUse->m_QueryID; // C
	}
	TCFuture<int> f_Data()
	{
		CDescription const &r = mp_Entries[0];
		CDescription const *pUse = &r;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	TCMap<int, CDescription> mp_Entries;
};
