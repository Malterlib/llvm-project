// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 340, static-storage finding 2: an annotation of this work written on
// a structured binding is a misuse reported at the binding and credited
// nowhere (lines marked // W must warn in one of the two checks, // C must
// stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_QueryID; char const *m_pSql; };
struct CPair { CDescription *m_p; int m_X; };
struct CEntry { int m_Value = 0; };
struct CTest : CActor
{
	TCFuture<int> f_Static()
	{
		auto &[pEntry DMibStaticStorage, X] = mp_Entries[0]; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: 'pEntry' is a structured binding declared with an annotation ('malterlib-static-storage'),{{.*}}
		CDescription *pUse = pEntry;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W (not reported by 2cf11641e6c3) credited nowhere
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	TCFuture<int> f_Plain()
	{
		auto &[pEntry, X] = mp_Entries[0];
		CDescription *pUse = pEntry;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	void f_Entries()
	{
		auto &[pEntry DMibActorEntriesOf(mp_Entries), X] = mp_Entries[0]; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: 'pEntry' is a structured binding declared with an annotation ('malterlib-actor-entries-of'{{.*}}
		(void)pEntry;
		(void)X;
	}
	TCMap<int, CPair> mp_Entries;
};
