// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DMAL_UNANNOTATED

// Functions declared to return an async destroy (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd, DMibRunsAtScopeEnd): what the guard reads replaced while it lives (N1).
// Each program of the design (reviews/design-async-destroy/tests) in a namespace of its own: a wrong function and its correct twin.
// The second run is the same code without the annotations (MAL_UNANNOTATED): what the check reported before them.

#include "malterlib-async-destroy.h"

// t03-handle-reassigned-synchronize.cpp: the card's case: the handle given to fg_SynchronizeOnExit reassigned while the guard lives; the twin reassigns after clearing the guard.
namespace NReal::NT03
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Guard.f_Clear();
	Actor = fg_MakeActor();
	co_return {};
}
}

// t04-handle-reassigned-destroy.cpp: the same through the listed fg_AsyncDestroy(TCActor &), which reads the handle at scope end too (225 real guards have this form); the twin copies the handle at the call (fg_AsyncDestroyByValue).
namespace NReal::NT04
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroyByValue(Actor);
	Actor = fg_MakeActor();
	co_return {};
}
}

// t05-handle-swapped.cpp: the held handle swapped while the guard lives; the twin swaps before the guard is made.
namespace NReal::NT05
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	fg_Swap(Actor, Other);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is swapped here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	fg_Swap(Actor, Other);
	auto Guard = co_await fg_AsyncDestroy(Actor);
	co_return {};
}
}

// t06-reassigned-on-one-way.cpp: reassigned on one way of a conditional; the twin runs the guard first on that way.
namespace NReal::NT06
{
TCFuture<int> fWrong(bool _bReplace)
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	if (_bReplace)
		Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect(bool _bReplace)
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	if (_bReplace)
	{
		co_await fg_Move(Guard);
		Actor = fg_MakeActor();
	}
	co_return {};
}
}

// t07-reassigned-through-alias.cpp: reassigned through a local reference to it; the twin only reads through the reference.
namespace NReal::NT07
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto &Alias = Actor;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Alias = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto &Alias = Actor;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	fg_UseConst(Alias);
	co_return {};
}
}

// t08-reassigned-in-lambda-called.cpp: reassigned in a lambda called in place; the twin's lambda only reads it.
namespace NReal::NT08
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[&] { Actor = fg_MakeActor(); }();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[&] { fg_UseConst(Actor); }();
	co_return {};
}
}

// t09-destroyed-early-then-cleared.cpp: the real tests' shape (11 guards): the held handle moved into its own f_Destroy, then the guard cleared: correct, and a move isn't on the list of changes; the wrong twin reassigns before the clear across a suspension.
namespace NReal::NT09
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_await fg_Work();
	Guard.f_Clear();
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	co_await fg_Work();
	Guard.f_Clear();
	Actor = fg_MakeActor();
	co_return {};
}
}

// t19-coroutine-wrapper-object-reassigned.cpp: CGitLaunches::f_Init's shape (15 real callers): a coroutine whose future gives the awaiter, its cleanup using the object (DMibResultEndsBeforeObject, verified by coroutine-unsafe-this); the object reassigned while the guard lives; the twin doesn't.
namespace NReal::NT19
{
struct CLaunchesW
{
	DMibReturnsAsyncDestroy DMibResultEndsBeforeObject TCUnsafeFuture<CAsyncDestroyAwaiter> f_Init()
	{
		co_return fg_AsyncDestroyGeneric([this]() -> TCFuture<int> { auto This = fg_Move(*this); co_return {}; });
	}
	int m_Value = 0;
};
TCFuture<int> fWrong()
{
	CLaunchesW Launches;
	auto Guard = co_await co_await Launches.f_Init();
	Launches = CLaunchesW();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Launches', which the guard of 'f_Init' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
struct CLaunchesC
{
	DMibReturnsAsyncDestroy DMibResultEndsBeforeObject TCUnsafeFuture<CAsyncDestroyAwaiter> f_Init()
	{
		co_return fg_AsyncDestroyGeneric([this]() -> TCFuture<int> { auto This = fg_Move(*this); co_return {}; });
	}
	int m_Value = 0;
};
TCFuture<int> fCorrect()
{
	CLaunchesC Launches;
	auto Guard = co_await co_await Launches.f_Init();
	co_return {};
}
}

// t25-handle-exchanged.cpp: the held handle given as the first argument of an exchange function while the guard lives; the twin exchanges another handle.
namespace NReal::NT25
{
TCFuture<int> fWrong()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Old = fg_Exchange(Actor, fg_MakeActor());
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is exchanged here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Old = fg_Exchange(Other, fg_MakeActor());
	co_return {};
}
}

// t26-object-reassigned.cpp: the object form fg_AsyncDestroy(CResource &): the object reassigned while the guard lives (the cleanup moves the new value out); the twin's member calls change it in place, which isn't a replacement (43 real guards do this).
namespace NReal::NT26
{
TCFuture<int> fWrong()
{
	CResource Resource;
	auto Guard = co_await fg_AsyncDestroy(Resource);
	Resource = CResource();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Resource', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is assigned here while the guard lives, so the cleanup acts on what it holds then, not on what it was given; change it only after the guard is run or cleared [malterlib-async-destroy]
	co_return {};
}

// The correct twin.
TCFuture<int> fCorrect()
{
	CResource Resource;
	auto Guard = co_await fg_AsyncDestroy(Resource);
	Resource.m_Value = 1;
	co_return {};
}
}
