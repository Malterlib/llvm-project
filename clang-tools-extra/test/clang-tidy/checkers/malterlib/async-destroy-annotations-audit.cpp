// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DMAL_UNANNOTATED

// Functions declared to return an async destroy (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd, DMibRunsAtScopeEnd): the
// first audit's findings (reviews/audit-async-destroy-1), each the audit's input as a wrong function with its correct twins.
// The second run is the same code without the annotations (MAL_UNANNOTATED): what the check reported before them.

#include "malterlib-async-destroy.h"

// F1: a held local replaced, then the guard run early: the early run reads what it holds then. Only a clear blocks.
namespace NReal::NF1
{
bool fg_Cond() noexcept;

// b01: replaced, then run early: synchronizes with the new actor.
TCFuture<int> fRunAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_await fg_Move(Guard);
	co_return {};
}

// b02: the destroy form: destroys the new actor.
TCFuture<int> fDestroyRunAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_await fg_Move(Guard);
	co_return {};
}

// b24: run early through a member call of the moved guard.
TCFuture<int> fWrapAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_await fg_Move(Guard).f_Wrap();
	co_return {};
}

// Run early by a cast to an rvalue reference, with nothing between that can end the frame.
TCFuture<int> fCastAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = Other;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_await static_cast<decltype(Guard) &&>(Guard);
	co_return {};
}

// Cleared on one way, run early on the other: the run reads it.
TCFuture<int> fClearOrRun()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = Other;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	if (fg_Cond())
		Guard.f_Clear();
	else
		co_await fg_Move(Guard);
	co_return {};
}

// b03, correct: run early, then replaced.
TCFuture<int> fRunBefore()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	co_await fg_Move(Guard);
	Actor = fg_MakeActor();
	co_return {};
}

// b04, correct: cleared, then replaced.
TCFuture<int> fClearBefore()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Guard.f_Clear();
	Actor = fg_MakeActor();
	co_return {};
}

// b05, correct: replaced, then cleared with nothing between that can end the frame.
TCFuture<int> fClearAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	TCActor<CTestActor> New = fg_MakeActor();
	Actor = fg_Move(New);
	Guard.f_Clear();
	co_return {};
}

// Correct: replaced, then cleared, then run (the run of a cleared guard does nothing).
TCFuture<int> fClearThenRun()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = Other;
	Guard.f_Clear();
	co_await fg_Move(Guard);
	co_return {};
}
}
