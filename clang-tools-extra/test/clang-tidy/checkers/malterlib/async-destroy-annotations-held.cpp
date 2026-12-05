// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DMAL_UNANNOTATED

// Functions declared to return an async destroy (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd, DMibRunsAtScopeEnd): what is given where the guard reads it when the scope ends (N2).
// Each program of the design (reviews/design-async-destroy/tests) in a namespace of its own: a wrong function and its correct twin.
// The second run is the same code without the annotations (MAL_UNANNOTATED): what the check reported before them.

#include "malterlib-async-destroy.h"

// t10-member-argument.cpp: a member given where the guard reads at scope end: another function of the actor can reassign it while this one is suspended; the twin gives a local copy.
namespace NReal::NT10
{
struct CWrong : CActor
{
	TCActor<CTestActor> mp_Actor;
	TCFuture<int> f_Run()
	{
		auto Guard = co_await fg_SynchronizeOnExit(mp_Actor);
	// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_SynchronizeOnExit' reads what is given to '_Actor' when the scope of its result ends, but 'mp_Actor' is a member, which can change or end before then where this function can't see it; give a local declared before the result [malterlib-async-destroy]
		co_return {};
	}
};

// The correct twin.
struct CCorrect : CActor
{
	TCActor<CTestActor> mp_Actor;
	TCFuture<int> f_Run()
	{
		auto Actor = mp_Actor;
		auto Guard = co_await fg_SynchronizeOnExit(Actor);
		co_return {};
	}
};
}

// t11-reference-parameter-argument.cpp: a coroutine's reference parameter given where the guard reads at scope end: what it refers to can be gone after the first suspension; the twin takes the handle by value (a frame copy).
namespace NReal::NT11
{
TCFuture<int> fWrong(TCActor<CTestActor> &_Actor)
{
	auto Guard = co_await fg_SynchronizeOnExit(_Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_SynchronizeOnExit' reads what is given to '_Actor' when the scope of its result ends, but '_Actor' is a parameter by reference, which can change or end before then where this function can't see it; give a local declared before the result [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect(TCActor<CTestActor> _Actor)
{
	auto Guard = co_await fg_SynchronizeOnExit(_Actor);
	co_return {};
}
}

// t23-temporary-argument.cpp: a temporary given to a DMibReadAtScopeEnd reference-to-const parameter (gone at the end of the statement); the twin gives a local.
namespace NReal::NT23
{
DMibReturnsAsyncDestroy CAsyncDestroyAwaiter fg_WrongOnExit(DMibReadAtScopeEnd TCActor<CTestActor> const &_Actor);
TCFuture<int> fWrong()
{
	auto Guard = co_await fg_WrongOnExit(fg_MakeActor());
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_WrongOnExit' reads what is given to '_Actor' when the scope of its result ends, but 'fg_MakeActor()' is a temporary, which can change or end before then where this function can't see it; give a local declared before the result [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}
}
