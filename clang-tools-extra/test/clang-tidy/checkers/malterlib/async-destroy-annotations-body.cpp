// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DMAL_UNANNOTATED

// Functions declared to return an async destroy (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd, DMibRunsAtScopeEnd): the verification of the bodies of the functions declared so.
// Each program of the design (reviews/design-async-destroy/tests) in a namespace of its own: a wrong function and its correct twin.
// The second run is the same code without the annotations (MAL_UNANNOTATED): what the check reported before them.

#include "malterlib-async-destroy.h"

// t12-wrapper-reads-after-suspension.cpp: a declared wrapper whose cleanup uses its DMibReadAtScopeEnd parameter after its first suspension (the caller's local is gone then); the twin moves it out first.
namespace NReal::NT12
{
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_WrongOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = &_Actor]() -> TCUnsafeFuture<int>
			{
				co_await fg_Work();
				co_await fg_Synchronize(*pActor);
				// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_Actor' is declared DMibReadAtScopeEnd, but the cleanup of 'fg_WrongOnExit' uses it after its first suspension, when what it refers to can be gone; use it before the cleanup first suspends [malterlib-async-destroy]
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroyByValue' uses 'pActor', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
				co_return {};
			}
		)
	;
}
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_CorrectOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = &_Actor]() -> TCUnsafeFuture<int>
			{
				auto Actor = fg_Move(*pActor);
				co_await fg_Work();
				co_await fg_Synchronize(Actor);
				co_return {};
			}
		)
	;
}
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t13-wrapper-undeclared-read.cpp: a declared wrapper whose cleanup refers to a reference parameter that isn't declared DMibReadAtScopeEnd (so its callers aren't told); the twin declares it.
namespace NReal::NT13
{
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_WrongOnExit(TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = &_Actor]() -> TCUnsafeFuture<int>
			// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_WrongOnExit' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses '_Actor' when the scope ends, which isn't declared DMibReadAtScopeEnd; declare it so, or give the cleanup a copy [malterlib-async-destroy]
			{
				co_await fg_Synchronize(*pActor);
				co_return {};
			}
		)
	;
}
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_CorrectOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = &_Actor]() -> TCUnsafeFuture<int>
			{
				co_await fg_Synchronize(*pActor);
				co_return {};
			}
		)
	;
}
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t14-wrapper-returns-other-awaiter.cpp: a declared wrapper that makes the awaiter itself instead of returning what a declared function gives (only the framework's primitives may, with a NOLINT that says so); the twin returns a declared call.
namespace NReal::NT14
{
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_WrongOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return TCAsyncDestroyAwaiter<TCActor<tf_CActor> &, TCActor<tf_CActor> &>(_Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_WrongOnExit' is declared to return an async destroy (DMibReturnsAsyncDestroy), but what it returns here may not be one; return what a function declared so gives [malterlib-async-destroy]
}
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_CorrectOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroy(_Actor);
}
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t15-wrapper-awaiter-refers-to-copy.cpp: a wrapper whose awaiter refers to its own by-value parameter, gone when it returns: the existing report, made in the wrapper's body (reported today too); the twin takes it by reference.
namespace NReal::NT15
{
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_WrongOnExit(TCActor<tf_CActor> _Actor)
{
	return fg_AsyncDestroy(_Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' refers to its cleanup function until it is co_awaited, but the function it is returned from destroys that first; use fg_AsyncDestroyByValue [malterlib-async-destroy]
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' refers to its cleanup function until it is co_awaited, but the function it is returned from destroys that first; use fg_AsyncDestroyByValue [malterlib-async-destroy]
}
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
template <typename tf_CActor>
DMibReturnsAsyncDestroy auto fg_CorrectOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
{
	return fg_AsyncDestroy(_Actor);
}
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t21-callable-wrapper-calls-late.cpp: a declared wrapper whose own cleanup suspends before it calls the given cleanup (the caller's locals are gone by then); the twin calls it first.
namespace NReal::NT21
{
template <typename tf_FCleanup>
DMibReturnsAsyncDestroy auto fg_WrongOnExit(DMibRunsAtScopeEnd tf_FCleanup &&_fCleanup)
{
	return fg_AsyncDestroyByValue
		(
			[fCleanup = fg_Forward<tf_FCleanup>(_fCleanup)]() mutable -> TCFuture<int>
			{
				co_await fg_Work();
				co_await fCleanup();
				// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_fCleanup' is declared DMibRunsAtScopeEnd, but the cleanup of 'fg_WrongOnExit' calls it after its own first suspension, when what it refers to can be gone; call it before the cleanup first suspends [malterlib-async-destroy]
				co_return {};
			}
		)
	;
}
TCFuture<int> fWrong()
{
	auto Guard = co_await fg_WrongOnExit([]() -> TCFuture<int> { co_return {}; });
	co_return {};
}

// The correct twin.
template <typename tf_FCleanup>
DMibReturnsAsyncDestroy auto fg_CorrectOnExit(DMibRunsAtScopeEnd tf_FCleanup &&_fCleanup)
{
	return fg_AsyncDestroyByValue
		(
			[fCleanup = fg_Forward<tf_FCleanup>(_fCleanup)]() mutable -> TCFuture<int>
			{
				auto Result = co_await fCleanup();
				co_await fg_Work();
				co_return {};
			}
		)
	;
}
TCFuture<int> fCorrect()
{
	auto Guard = co_await fg_CorrectOnExit([]() -> TCFuture<int> { co_return {}; });
	co_return {};
}
}

// t22-address-captured-by-copy.cpp: a gap of the existing cleanup rule (no wrapper): the address of a local captured by copy and used after the cleanup's first suspension; the twin uses it before.
namespace NReal::NT22
{
TCFuture<int> fWrong()
{
	CResource Resource;
	auto Guard = co_await fg_AsyncDestroy([pResource = &Resource]() -> TCFuture<int> { co_await fg_Work(); co_await pResource->f_Destroy(); co_return {}; });
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pResource', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pResource', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	CResource Resource;
	auto Guard = co_await fg_AsyncDestroy([pResource = &Resource]() -> TCFuture<int> { auto R = fg_Move(*pResource); co_await fg_Work(); co_await R.f_Destroy(); co_return {}; });
	co_return {};
}
}
