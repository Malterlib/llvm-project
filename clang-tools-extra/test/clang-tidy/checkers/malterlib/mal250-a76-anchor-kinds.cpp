// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 76 (the sanitizer lane of the full tier of bdf7088a9945, finding [1]): a place's root is anchored at a
// declaration, an expression or nothing by its kind; the solver's parameterOf read the anchor of a summarized callee's
// temporary (an expression) as a declaration, a use-after-poison under AddressSanitizer reached through the store of a
// copy into the summary's cells (the input differential-corpus/343-entries-of/p16.cpp, reduced from the probes; also
// Malterlib7's SQL_PostgresDatabase_Backend.cpp). Every read of the anchor now goes through CPlace::anchorDecl /
// anchorStmt, which switch over the root kinds; this test pins the reports (the read itself is only visible to a
// sanitizer build: the remote tier's ASan lane runs this file; finding [3], genericRoot's read, is
// mal250-a72-phase-rows-groups.cpp's and -boundaries.cpp's).

#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		co_await fg_Suspend();
		co_return _p->m_Value;
	}
	void f_Call(TCActor<CApp> const &_Self)
	{
		_Self(&CApp::f_Take, mp_Pool.f_GetFirst()); // W: an actor call
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
		f_Take(mp_Pool.f_GetFirst()); // C
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
};
