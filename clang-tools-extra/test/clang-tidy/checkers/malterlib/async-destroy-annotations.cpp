// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DMAL_UNANNOTATED

// Functions declared to return an async destroy (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd, DMibRunsAtScopeEnd): the annotations, their misuses and the credit at calls.
// Each program of the design (reviews/design-async-destroy/tests) in a namespace of its own: a wrong function and its correct twin.
// The second run is the same code without the annotations (MAL_UNANNOTATED): what the check reported before them.

#include "malterlib-async-destroy.h"

// t01-wrapper-awaiter-kept.cpp: the awaiter of a declared wrapper kept in a local and awaited later (the existing rule, credited by the annotation).
namespace NReal::NT01
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Awaiter = fg_SynchronizeOnExit(Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_SynchronizeOnExit' schedules the cleanup when it is co_awaited; co_await it and keep the result in a named variable [malterlib-async-destroy]
	auto Guard = co_await fg_Move(Awaiter);
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	co_return {};
}
}

// t02-wrapper-guard-moved.cpp: the guard of a declared wrapper moved elsewhere; its twin runs it early on purpose.
namespace NReal::NT02
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Other = fg_Move(Guard);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the result of 'fg_SynchronizeOnExit' is moved, so the cleanup can run after the locals it refers to are gone; keep it in its variable [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	co_await fg_Move(Guard);
	co_return {};
}
}

// t16-misuse-parameter-without-function.cpp: DMibReadAtScopeEnd on a parameter of a function not declared DMibReturnsAsyncDestroy: a misuse, credited nowhere; the twin declares the function.
namespace NReal::NT16
{
template <typename tf_CActor>
auto fg_WrongOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_Actor' is declared DMibReadAtScopeEnd, but 'fg_WrongOnExit' isn't declared to return an async destroy (DMibReturnsAsyncDestroy), so nothing reads it when a scope ends; it credits nothing [malterlib-async-destroy]
{
	return fg_AsyncDestroy(_Actor);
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

// t17-misuse-by-value-parameter.cpp: DMibReadAtScopeEnd on a by-value parameter (the caller's argument is copied, nothing of the caller's is read): a misuse; the twin takes it by reference.
namespace NReal::NT17
{
DMibReturnsAsyncDestroy CAsyncDestroyAwaiter fg_WrongOnExit(DMibReadAtScopeEnd TCActor<CTestActor> _Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_Actor' is declared DMibReadAtScopeEnd, but it is a parameter by value, a copy of its own that the caller can't change; take it by reference, or remove the annotation [malterlib-async-destroy]
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
DMibReturnsAsyncDestroy CAsyncDestroyAwaiter fg_CorrectOnExit(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor);
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t18-misuse-not-an-awaiter.cpp: DMibReturnsAsyncDestroy on a function whose result can't be awaited for a guard: a misuse; the twin returns the awaiter.
namespace NReal::NT18
{
DMibReturnsAsyncDestroy int fg_WrongOnExit(TCActor<CTestActor> &_Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_WrongOnExit' is declared to return an async destroy (DMibReturnsAsyncDestroy), but it returns 'int', which can't be awaited for a guard; it credits nothing [malterlib-async-destroy]
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	int Value = fg_WrongOnExit(Actor);
	co_return {};
}

// The correct twin.
DMibReturnsAsyncDestroy CAsyncDestroyAwaiter fg_CorrectOnExit(TCActor<CTestActor> &_Actor);
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_CorrectOnExit(Actor);
	co_return {};
}
}

// t20-callable-wrapper-cleanup-rule.cpp: a declared wrapper given the cleanup lambda (DMibRunsAtScopeEnd): the existing cleanup rule applies to the lambda at the wrapper's call; the twin copies before its first suspension.
namespace NReal::NT20
{
template <typename tf_FCleanup>
DMibReturnsAsyncDestroy auto fg_CleanupOnExit(DMibRunsAtScopeEnd tf_FCleanup &&_fCleanup)
{
	return fg_AsyncDestroyLogError(fg_Forward<tf_FCleanup>(_fCleanup));
}
TCFuture<int> fWrong()
{
	CResource Resource;
	auto Guard = co_await fg_CleanupOnExit([&Resource]() -> TCFuture<int> { co_await fg_Work(); co_await Resource.f_Destroy(); co_return {}; });
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the cleanup function of 'fg_CleanupOnExit' uses 'Resource', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	CResource Resource;
	auto Guard = co_await fg_CleanupOnExit([&Resource]() -> TCFuture<int> { auto R = fg_Move(Resource); co_await fg_Work(); co_await R.f_Destroy(); co_return {}; });
	co_return {};
}
}

// t24-unrelated-function-of-the-name.cpp: reported TODAY by name although it is correct: an unrelated function named fg_AsyncDestroy in another namespace; under the proposal only declarations decide (both functions are correct code).
namespace NReal::NT24
{
namespace NOther
{
	struct CNotAGuard
	{
	};
	CNotAGuard fg_AsyncDestroy(int _Value);
}
TCFuture<int> fWrong()
{
	// Correct code; the "wrong" slot holds the false positive of today.
	auto Value = NOther::fg_AsyncDestroy(1);
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' schedules the cleanup when it is co_awaited; co_await it and keep the result in a named variable [malterlib-async-destroy]
// CHECK-MESSAGES: :[[@LINE-2]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' schedules the cleanup when it is co_awaited; co_await it and keep the result in a named variable [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	auto Value = NOther::fg_AsyncDestroy(2);
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' schedules the cleanup when it is co_awaited; co_await it and keep the result in a named variable [malterlib-async-destroy]
// CHECK-MESSAGES: :[[@LINE-2]]:{{[0-9]+}}: warning: 'fg_AsyncDestroy' schedules the cleanup when it is co_awaited; co_await it and keep the result in a named variable [malterlib-async-destroy]
	co_return {};
}
}
