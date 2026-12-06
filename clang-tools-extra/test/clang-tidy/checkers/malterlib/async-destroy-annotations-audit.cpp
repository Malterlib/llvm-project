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

// F7: a listed name declared DMibReturnsAsyncDestroy whose declaration credits no cleanup keeps the table's cleanup,
// argument 0: the cleanup rule still applies at its calls.
namespace NReal::NF7
{
namespace NListed
{
	// m11: DMibRunsAtScopeEnd misused on a parameter that can't hold a callable.
	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyLogError(tf_FDestroy &&_fDestroy, DMibRunsAtScopeEnd int _Unused = 0)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_Unused' is declared DMibRunsAtScopeEnd, but its type can't hold a callable, so it can't be the cleanup; declare the parameter of the cleanup so instead [malterlib-async-destroy]
	{
		return NReal::fg_AsyncDestroyByValue(fg_Forward<tf_FDestroy>(_fDestroy)); // NOLINT(malterlib-async-destroy): makes the awaiter
	}
	// m13: declared so without DMibRunsAtScopeEnd.
	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyGeneric(tf_FDestroy &&_fDestroy)
	{
		return NReal::fg_AsyncDestroyByValue(fg_Forward<tf_FDestroy>(_fDestroy)); // NOLINT(malterlib-async-destroy): makes the awaiter
	}
	// Declared so with the cleanup credited.
	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroy(DMibRunsAtScopeEnd tf_FDestroy &&_fDestroy)
	{
		return NReal::fg_AsyncDestroyByValue(fg_Forward<tf_FDestroy>(_fDestroy)); // NOLINT(malterlib-async-destroy): makes the awaiter
	}
}

TCFuture<int> fMisused()
{
	int Value = 0;
	auto Guard = co_await NListed::fg_AsyncDestroyLogError
		(
			[&Value]() -> TCFuture<int>
			{
				co_await fg_Work();
				Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroyLogError' uses 'Value', which it captures by reference, after its first suspension{{.*}}
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroyLogError' uses 'Value', which it captures by reference, after its first suspension{{.*}}
				co_return {};
			}
		)
	;
	co_return {};
}

TCFuture<int> fForgotten()
{
	int Value = 0;
	auto Guard = co_await NListed::fg_AsyncDestroyGeneric
		(
			[&Value]() -> TCFuture<int>
			{
				co_await fg_Work();
				Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroyGeneric' uses 'Value', which it captures by reference, after its first suspension{{.*}}
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroyGeneric' uses 'Value', which it captures by reference, after its first suspension{{.*}}
				co_return {};
			}
		)
	;
	co_return {};
}

TCFuture<int> fCredited()
{
	int Value = 0;
	auto Guard = co_await NListed::fg_AsyncDestroy
		(
			[&Value]() -> TCFuture<int>
			{
				co_await fg_Work();
				Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroy' uses 'Value', which it captures by reference, after its first suspension{{.*}}
// CHECK-MESSAGES-UNANNOTATED: :[[@LINE-2]]:{{[0-9]+}}: warning: the cleanup function of 'fg_AsyncDestroy' uses 'Value', which it captures by reference, after its first suspension{{.*}}
				co_return {};
			}
		)
	;
	co_return {};
}

// The correct twins: what is captured by reference used before the first suspension.
TCFuture<int> fMisusedCorrect()
{
	int Value = 0;
	auto Guard = co_await NListed::fg_AsyncDestroyLogError
		(
			[&Value]() -> TCFuture<int>
			{
				Value = 1;
				co_await fg_Work();
				co_return {};
			}
		)
	;
	co_return {};
}

TCFuture<int> fForgottenCorrect()
{
	int Value = 0;
	auto Guard = co_await NListed::fg_AsyncDestroyGeneric
		(
			[&Value]() -> TCFuture<int>
			{
				Value = 1;
				co_await fg_Work();
				co_return {};
			}
		)
	;
	co_return {};
}

// A listed name whose argument 0 is declared DMibReadAtScopeEnd has no cleanup argument: the handle isn't one.
TCFuture<int> fReadHandle()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	co_return {};
}
}

// F3: the held local given to a reference parameter of a lambda that runs where it is called, whose body replaces it,
// as one the lambda captures by reference is.
namespace NReal::NF3
{
// a16: called where it is written.
TCFuture<int> fInPlace()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[](TCActor<CTestActor> &_Actor) { _Actor = fg_MakeActor(); }(Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// a17: a local helper lambda, called with the held local.
TCFuture<int> fHelper()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto fReset = [](TCActor<CTestActor> &_Actor) { _Actor = fg_MakeActor(); };
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	fReset(Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// c12: a generic lambda by forwarding reference.
TCFuture<int> fGeneric()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[](auto &&_Actor) { _Actor = fg_MakeActor(); }(Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// c13: fg_CallSafe of a coroutine lambda given the held local.
TCFuture<int> fCallSafe()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	co_await fg_CallSafe([](TCActor<CTestActor> &_Actor) -> TCFuture<int> { _Actor = fg_MakeActor(); co_return {}; }, Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// Through a nested lambda that captures the parameter by reference, and swapped.
TCFuture<int> fNested()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[&Other](TCActor<CTestActor> &_Actor) { [&] { fg_Swap(_Actor, Other); }(); }(Actor);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is swapped here while the guard lives{{.*}}
	co_return {};
}

// The correct twins: another local given, a parameter by value, one only read, and the guard cleared first.
TCFuture<int> fOther()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[](TCActor<CTestActor> &_Actor) { _Actor = fg_MakeActor(); }(Other);
	co_return {};
}

TCFuture<int> fByValue()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[](TCActor<CTestActor> _Actor) { _Actor = fg_MakeActor(); }(Actor);
	co_return {};
}

TCFuture<int> fRead()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	[&Other](TCActor<CTestActor> &_Actor) { Other = _Actor; }(Actor);
	co_return {};
}

TCFuture<int> fCleared()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto fReset = [](TCActor<CTestActor> &_Actor) { _Actor = fg_MakeActor(); };
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Guard.f_Clear();
	fReset(Actor);
	co_return {};
}
}

// F2: the held local replaced by a scope exit that runs while the guard lives: one declared after the guard runs at
// its own end, which comes first; also one called early, and one that is a discarded temporary.
namespace NReal::NF2
{
bool fg_Cond() noexcept;

// e09: declared after the guard.
TCFuture<int> fAfter()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
		{
			Actor = fg_MakeActor();
		}
	;
	co_return {};
}

// The destroy form, swapping.
TCFuture<int> fDestroyForm()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	auto Reset = g_OnScopeExit / [&] { fg_Swap(Actor, Other); };
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is swapped here while the guard lives{{.*}}
	co_return {};
}

// Declared after the guard in an inner block: ends while the guard lives.
TCFuture<int> fInnerBlock()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	{
		auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	}
	co_return {};
}

// Declared before the guard, but run early while it lives.
TCFuture<int> fRunEarly()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Reset();
	co_return {};
}

// A discarded temporary, which runs at the end of its statement.
TCFuture<int> fTemporary()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	(void)(g_OnScopeExit / [&] { Actor = fg_MakeActor(); });
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// Cleared on one way only: on the other it runs.
TCFuture<int> fClearedOnOneWay()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	if (fg_Cond())
		Reset.f_Clear();
	co_return {};
}

// Cleared at the end, but a suspension before, where the frame can end, runs it before the guard.
TCFuture<int> fSuspendedBeforeClear()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_await fg_Work();
	Reset.f_Clear();
	co_return {};
}

// Correct: cleared before the suspension.
TCFuture<int> fClearedBeforeSuspension()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
	Reset.f_Clear();
	co_await fg_Work();
	co_return {};
}

// e10, correct: declared before the guard: runs after it.
TCFuture<int> fBefore()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Reset = g_OnScopeExit / [&]
		{
			Actor = fg_MakeActor();
		}
	;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	co_return {};
}

// Correct: the scope exit cleared before it ends.
TCFuture<int> fScopeExitCleared()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
	Reset.f_Clear();
	co_return {};
}

// Correct: the guard cleared before the scope exit runs.
TCFuture<int> fGuardCleared()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor = fg_MakeActor(); };
	Guard.f_Clear();
	co_return {};
}

// Correct: a scope exit that only reads the handle, and one that replaces another local.
TCFuture<int> fReadOnly()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Read = g_OnScopeExit / [&] { fg_UseConst(Actor); };
	auto Reset = g_OnScopeExit / [&] { Other = fg_MakeActor(); };
	co_return {};
}

// A stated limit, not reported: a later local whose own destructor replaces the handle through a reference it holds
// (e11), and a hand-written helper that runs a lambda it holds (e12).
struct CResetOnExit
{
	TCActor<CTestActor> &m_Actor;
	~CResetOnExit()
	{
		m_Actor = fg_MakeActor();
	}
};
template <typename tf_F>
struct TCOnExit
{
	tf_F m_f;
	~TCOnExit()
	{
		m_f();
	}
};
template <typename tf_F>
TCOnExit<tf_F> fg_MyOnExit(tf_F _f)
{
	return {_f};
}

TCFuture<int> fDestructorLimit()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	CResetOnExit Reset{Actor};
	co_return {};
}

TCFuture<int> fHelperLimit()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Reset = fg_MyOnExit([&] { Actor = fg_MakeActor(); });
	co_return {};
}
}

// F6: a wrapper whose cleanup uses what a pointer parameter points to when the scope ends: a pointer parameter can't
// be declared DMibReadAtScopeEnd, so what callers give it would be checked by nothing.
namespace NReal::NF6
{
// v14: the pointer copied.
DMibReturnsAsyncDestroy inline auto fCopied(TCActor<CTestActor> *_pActor)
{
	return fg_AsyncDestroyByValue
		(
			[_pActor]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fCopied' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses what '_pActor' points to when the scope ends, and a pointer parameter can't be declared DMibReadAtScopeEnd; take what it points to by reference, declared so, or give the cleanup a copy [malterlib-async-destroy]
			{
				return NPrivate::fg_SynchronizeWithActor(*_pActor);
			}
		)
	;
}

// v31: a reference bound to what it points to.
DMibReturnsAsyncDestroy inline auto fBound(TCActor<CTestActor> *_pActor)
{
	return fg_AsyncDestroyByValue
		(
			[&Actor = *_pActor]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fBound' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses what '_pActor' points to when the scope ends{{.*}}
			{
				return NPrivate::fg_SynchronizeWithActor(Actor);
			}
		)
	;
}

// Copied under another name.
DMibReturnsAsyncDestroy inline auto fRenamed(TCActor<CTestActor> *_pActor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = _pActor]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fRenamed' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses what '_pActor' points to when the scope ends{{.*}}
			{
				return NPrivate::fg_SynchronizeWithActor(*pActor);
			}
		)
	;
}

// Correct: the cleanup is given a copy of what it points to.
DMibReturnsAsyncDestroy inline auto fCopyOfPointee(TCActor<CTestActor> *_pActor)
{
	return fg_AsyncDestroyByValue
		(
			[Actor = *_pActor]() -> TCFuture<int>
			{
				return NPrivate::fg_SynchronizeWithActor(Actor);
			}
		)
	;
}

// Correct: taken by reference and declared so.
DMibReturnsAsyncDestroy inline auto fByReference(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = &_Actor]() -> TCFuture<int>
			{
				return NPrivate::fg_SynchronizeWithActor(*pActor);
			}
		)
	;
}
}

// F5: the address of a local of the wrapper given to the cleanup not written as `&Local`: the slot analysis tells
// what the pointer points to.
namespace NReal::NF5
{
template <typename t_CType>
t_CType *fg_AddressOf(t_CType &_Value)
{
	return &_Value;
}

// v04: through a helper that gives the address.
DMibReturnsAsyncDestroy inline auto fHelper(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	TCActor<CTestActor> Copy = _Actor;
	return fg_AsyncDestroyByValue
		(
			[pActor = fg_AddressOf(Copy)]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fHelper' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses 'Copy' when the scope ends, which isn't declared DMibReadAtScopeEnd; declare it so, or give the cleanup a copy [malterlib-async-destroy]
			{
				return NPrivate::fg_SynchronizeWithActor(*pActor);
			}
		)
	;
}

// v05: through a pointer local assigned after it is declared.
DMibReturnsAsyncDestroy inline auto fAssigned(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	TCActor<CTestActor> Copy = _Actor;
	TCActor<CTestActor> *pCopy = nullptr;
	pCopy = &Copy;
	return fg_AsyncDestroyByValue
		(
			[pCopy]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fAssigned' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses 'Copy' when the scope ends{{.*}}
			{
				return NPrivate::fg_SynchronizeWithActor(*pCopy);
			}
		)
	;
}

// A reference bound to what a local pointer points to.
DMibReturnsAsyncDestroy inline auto fBoundThroughPointer(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	TCActor<CTestActor> Copy = _Actor;
	TCActor<CTestActor> *pCopy = &Copy;
	return fg_AsyncDestroyByValue
		(
			[&Actor = *pCopy]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fBoundThroughPointer' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses 'Copy' when the scope ends{{.*}}
			{
				return NPrivate::fg_SynchronizeWithActor(Actor);
			}
		)
	;
}

// Correct: the read parameter's address through the helper, and through a pointer local assigned after it is declared.
DMibReturnsAsyncDestroy inline auto fHelperRead(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	return fg_AsyncDestroyByValue
		(
			[pActor = fg_AddressOf(_Actor)]() -> TCFuture<int>
			{
				return NPrivate::fg_SynchronizeWithActor(*pActor);
			}
		)
	;
}

DMibReturnsAsyncDestroy inline auto fAssignedRead(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	TCActor<CTestActor> *pActor = nullptr;
	pActor = &_Actor;
	return fg_AsyncDestroyByValue
		(
			[pActor]() -> TCFuture<int>
			{
				return NPrivate::fg_SynchronizeWithActor(*pActor);
			}
		)
	;
}
}

// F4: a placement new into the held local through what the placement argument points to, however it is written.
inline void *operator new(decltype(sizeof(0)), void *_pWhere) noexcept
{
	return _pWhere;
}

namespace NReal::NF4
{
// a13: through a pointer local made of its address.
TCFuture<int> fPointer()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto *pActor = &Actor;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	new (pActor) TCActor<CTestActor>(fg_MakeActor());
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is remade here while the guard lives{{.*}}
	co_return {};
}

// a14: through a cast of its address.
TCFuture<int> fCast()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	new (static_cast<void *>(&Actor)) TCActor<CTestActor>(fg_MakeActor());
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is remade here while the guard lives{{.*}}
	co_return {};
}

// a12: its address as it is.
TCFuture<int> fAddress()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	new (&Actor) TCActor<CTestActor>(fg_MakeActor());
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is remade here while the guard lives{{.*}}
	co_return {};
}

// Correct: into another local through a pointer, and into the held local after the guard is cleared.
TCFuture<int> fOther()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto *pOther = &Other;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	new (pOther) TCActor<CTestActor>(fg_MakeActor());
	co_return {};
}

TCFuture<int> fCleared()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto *pActor = &Actor;
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	Guard.f_Clear();
	new (pActor) TCActor<CTestActor>(fg_MakeActor());
	co_return {};
}
}

// G1: the copy of the cleanup called first inside a lambda called where it is written: called before the cleanup's
// first suspension.
namespace NReal::NG1
{
bool fg_Cond() noexcept;

// v21, correct.
DMibReturnsAsyncDestroy inline auto fInPlace(DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fDestroy)
{
	return fg_AsyncDestroyByValue
		(
			[fDestroy = fg_Move(_fDestroy)]() mutable -> TCFuture<int>
			{
				auto Future = [&] { return fDestroy(); }();
				co_await fg_Work();
				co_await fg_Move(Future);
				co_return {};
			}
		)
	;
}

// Wrong: the lambda calls it on one way only.
DMibReturnsAsyncDestroy inline auto fOneWay(DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fDestroy)
{
	return fg_AsyncDestroyByValue
		(
			[fDestroy = fg_Move(_fDestroy)]() mutable -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: '_fDestroy' is declared DMibRunsAtScopeEnd, but the cleanup of 'fOneWay' calls it after its own first suspension{{.*}}
			{
				auto Future = [&]
					{
						if (fg_Cond())
							return fDestroy();
						return TCFuture<int>();
					}
				();
				co_await fg_Work();
				co_await fg_Move(Future);
				co_return {};
			}
		)
	;
}
}

// G2: the read parameter passed on through a cast to its own type is the parameter.
namespace NReal::NG2
{
// w03, correct.
DMibReturnsAsyncDestroy inline auto fCast(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	return fg_SynchronizeOnExit(static_cast<TCActor<CTestActor> &>(_Actor));
}

// Wrong: a local of its own, cast the same way.
DMibReturnsAsyncDestroy inline auto fCastLocal(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
{
	TCActor<CTestActor> Local = _Actor;
	return fg_SynchronizeOnExit(static_cast<TCActor<CTestActor> &>(Local));
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fCastLocal' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses {{.*}} when the scope ends, which isn't declared DMibReadAtScopeEnd{{.*}}
}
}

// N2's words for a local reference bound to a member: a member.
namespace NReal::NN2
{
struct CHolder
{
	// d01.
	TCFuture<int> fAlias()
	{
		auto &Alias = mp_Actor;
		auto Guard = co_await fg_SynchronizeOnExit(Alias);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fg_SynchronizeOnExit' reads what is given to '_Actor' when the scope of its result ends, but 'Alias' is a member, which can change or end before then where this function can't see it; give a local declared before the result [malterlib-async-destroy]
		co_return {};
	}

	// Correct: bound to a local.
	TCFuture<int> fLocalAlias()
	{
		TCActor<CTestActor> Actor = fg_MakeActor();
		auto &Alias = Actor;
		auto Guard = co_await fg_SynchronizeOnExit(Alias);
		co_return {};
	}

	TCActor<CTestActor> mp_Actor;
};
}

// The stated limits the documentation names, as they behave.
namespace NReal::NLimits
{
bool fg_Cond() noexcept;

// A change in place by a later scope exit isn't a replacement: the guard then acts on an empty handle, and the actor
// fg_AsyncDestroy was given is never destroyed. Not reported.
TCFuture<int> fClearedInPlace()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Guard = co_await fg_AsyncDestroy(Actor);
	auto Reset = g_OnScopeExit / [&] { Actor.f_Clear(); };
	co_return {};
}

// b10, correct but reported: replaced, then given back what it held, with nothing between that can end the frame.
TCFuture<int> fRestored()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto Saved = Actor;
	Actor = Other;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	Actor = fg_Move(Saved);
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// b18, correct but reported: cleared through a pointer to the guard.
TCFuture<int> fClearedThroughPointer()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	TCActor<CTestActor> Other = fg_MakeActor();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	auto *pGuard = &Guard;
	Actor = Other;
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	pGuard->f_Clear();
	co_return {};
}

// f01, correct but reported: cleared and replaced under the same condition.
TCFuture<int> fSameCondition()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	bool bReplace = fg_Cond();
	auto Guard = co_await fg_SynchronizeOnExit(Actor);
	if (bReplace)
		Guard.f_Clear();
	co_await fg_Work();
	if (bReplace)
		Actor = fg_MakeActor();
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}
}

// A stated limit, reported though correct (the second audit's interim note; Assignment 47 item 3a): a pointer parameter
// copied into the cleanup is judged by what it designates, not by how the cleanup uses it, so a cleanup that only
// compares the pointer is reported as one that uses what it points to. Telling the two apart needs the uses of the
// capture in the cleanup's body, which the classification of the captures doesn't read.
namespace NReal::NComparedOnly
{
DMibReturnsAsyncDestroy inline auto fComparedOnly(TCActor<CTestActor> *_pActor, TCActor<CTestActor> _Actor)
{
	return fg_AsyncDestroyByValue
		(
			[_pActor, Actor = _Actor]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'fComparedOnly' is declared to return an async destroy (DMibReturnsAsyncDestroy), but its cleanup uses what '_pActor' points to when the scope ends{{.*}}
			{
				if (_pActor == nullptr)
					return NPrivate::fg_SynchronizeWithActor(Actor);
				return NPrivate::fg_SynchronizeWithActor(Actor);
			}
		)
	;
}
}
