// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

#include "malterlib-concurrency.h"

// The cleanup of fg_AsyncDestroy uses what it refers to only until its first
// suspension: after it, the locals of the coroutine declared before the guard
// can be gone. A pointer it captures by copy, the address of such a local or a
// copy of a local pointer to one, refers to it as a capture by reference does.
// Lines marked W must be reported, lines marked C must not.

struct CTarget
{
	TCFuture<int> f_Destroy();
	int m_Value = 0;
};

TCFuture<int> fg_Suspend();
void fg_Read(CTarget const *_pTarget);
CTarget g_Target;

// The address of a local captured by copy, used after the first suspension.
TCFuture<int> fg_AddressCaptured()
{
	CTarget Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &Target]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_await pTarget->f_Destroy(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pTarget', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
				co_return 0;
			}
		)
	;
	co_return 0;
}

// Its twin: used before the first suspension, which is where it is awaited.
TCFuture<int> fg_AddressCapturedUsedFirst()
{
	CTarget Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &Target]() -> TCFuture<int>
			{
				co_await pTarget->f_Destroy(); // C
				co_return 0;
			}
		)
	;
	co_return 0;
}

// Its twin: moved out before the first suspension.
TCFuture<int> fg_AddressCapturedMovedOut()
{
	CTarget Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &Target]() -> TCFuture<int>
			{
				CTarget Moved = fg_Move(*pTarget);
				co_await fg_Suspend();
				co_await Moved.f_Destroy(); // C
				co_return 0;
			}
		)
	;
	co_return 0;
}

// A local pointer to a local, captured by copy.
TCFuture<int> fg_PointerCopied()
{
	CTarget Target;
	CTarget *pTarget = &Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				fg_Read(pTarget); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pTarget', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
				co_return 0;
			}
		)
	;
	co_return 0;
}

// Its twin: a pointer to a global, which outlives the cleanup.
TCFuture<int> fg_GlobalPointerCopied()
{
	CTarget *pTarget = &g_Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				fg_Read(pTarget); // C
				co_return 0;
			}
		)
	;
	co_return 0;
}

// Through a copy made in the cleanup before the suspension.
TCFuture<int> fg_AddressCopiedAgain()
{
	CTarget Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &Target]() -> TCFuture<int>
			{
				CTarget *pCopy = pTarget;
				co_await fg_Suspend();
				co_return pCopy->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pCopy', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
			}
		)
	;
	co_return 0;
}

// Its twin: the copy pointed elsewhere before the suspension.
TCFuture<int> fg_AddressCopiedRepointed()
{
	CTarget Target;
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &Target]() -> TCFuture<int>
			{
				CTarget *pCopy = pTarget;
				pCopy = &g_Target;
				co_await fg_Suspend();
				co_return pCopy->m_Value; // C
			}
		)
	;
	co_return 0;
}

// The address of a reference parameter of the coroutine.
TCFuture<int> fg_ParameterAddressCaptured(CTarget &_Target)
{
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pTarget = &_Target]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return pTarget->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: the cleanup function of 'fg_AsyncDestroy' uses 'pTarget', which it captures by reference, after its first suspension, where the reference is gone; copy or move it into a local before the suspension [malterlib-async-destroy]
			}
		)
	;
	co_return 0;
}

// Its twin: a copy of the value, not of the address.
TCFuture<int> fg_ParameterValueCaptured(CTarget &_Target)
{
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[Target = _Target]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return Target.m_Value; // C
			}
		)
	;
	co_return 0;
}

// In code that runs to completion, the cleanup ends before the coroutine,
// while its parameters are there, also through their addresses.
#define DMibEdgeRunsToCompletion [[clang::annotate("malterlib-runs-to-completion")]]
DMibEdgeRunsToCompletion TCFuture<int> fg_RunsToCompletionAddress(int _Value)
{
	auto Cleanup = co_await fg_AsyncDestroy
		(
			[pValue = &_Value]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return *pValue; // C
			}
		)
	;
	co_return 0;
}
