// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -w
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=UNANNOTATED %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -w -DMAL_UNANNOTATED

// Functions declared to return an async destroy: the real fg_SynchronizeOnExit
// (Malterlib_Concurrency_AsyncDestroy.h, both overloads, whose cleanup isn't a
// coroutine: it calls once and returns the future), its real users' shapes
// with the five wrong edits of each, and the rows of the misuses, of what is
// given where the guard reads it (N2) and of what replaces it (N1) that the
// design's programs don't have. Lines marked W must be reported, C must not.
// The second run is the same code without the annotations (MAL_UNANNOTATED).

#include "malterlib-async-destroy.h"

namespace NReal
{

// The coroutine tests' shape: a handle local, synchronized on exit.
TCFuture<int> fg_SynchronizeHandle()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor); // C
	co_await fg_Work();
	co_return {};
}

// CommitRepos' shape: a blocking actor checkout, synchronized on exit.
TCFuture<int> fg_SynchronizeCheckout()
{
	auto BlockingActorCheckout = fg_BlockingActor();
	auto SynchronizeWithActor = co_await fg_SynchronizeOnExit(BlockingActorCheckout); // C
	co_await fg_Work();
	co_return {};
}

// The concepts of the tests name it where nothing is evaluated.
template <typename t_CActor>
concept cCanSynchronizeOnExit = requires (TCActor<t_CActor> &_Actor)
	{
		fg_SynchronizeOnExit(_Actor); // C
	}
;
static_assert(cCanSynchronizeOnExit<CTestActor>);

// The five wrong edits of the handle form.
TCFuture<int> fg_HandleReassigned()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	Actor = fg_MakeActor(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

struct CHandleOwner : CActor
{
	TCFuture<int> f_MemberGiven()
	{
		auto Synchronize = co_await fg_SynchronizeOnExit(mp_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_SynchronizeOnExit' reads what is given to '_Actor' when the scope of its result ends, but 'mp_Actor' is a member{{.*}}
		co_return {};
	}
	TCActor<CTestActor> mp_Actor;
};

// A temporary doesn't compile for the real `TCActor &` parameter (the
// framework's own concept test says so): its counterpart is t23's `const &`.

TCFuture<int> fg_HandleGuardNotKept()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	co_await fg_SynchronizeOnExit(Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the result of co_awaiting 'fg_SynchronizeOnExit' is not kept in a named variable{{.*}}
	co_return {};
}

TCFuture<int> fg_HandleGuardMoved()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	auto Other = fg_Move(Synchronize); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: the result of 'fg_SynchronizeOnExit' is moved{{.*}}
	co_return {};
}

// The five wrong edits of the checkout form.
TCFuture<int> fg_CheckoutReassigned()
{
	auto Checkout = fg_BlockingActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Checkout);
	Checkout = fg_BlockingActor(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Checkout', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

struct CCheckoutOwner : CActor
{
	TCFuture<int> f_MemberGiven()
	{
		auto Synchronize = co_await fg_SynchronizeOnExit(mp_Checkout); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_SynchronizeOnExit' reads what is given to '_Checkout' when the scope of its result ends, but 'mp_Checkout' is a member{{.*}}
		co_return {};
	}
	CBlockingActorCheckout mp_Checkout = fg_BlockingActor();
};

TCFuture<int> fg_CheckoutGuardNotKept()
{
	auto Checkout = fg_BlockingActor();
	co_await fg_SynchronizeOnExit(Checkout); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the result of co_awaiting 'fg_SynchronizeOnExit' is not kept in a named variable{{.*}}
	co_return {};
}

TCFuture<int> fg_CheckoutGuardMoved()
{
	auto Checkout = fg_BlockingActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Checkout);
	auto Other = fg_Move(Synchronize); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: the result of 'fg_SynchronizeOnExit' is moved{{.*}}
	co_return {};
}

// The checkout's own fg_AsyncDestroy, listed by name: the table makes its
// checkout the cleanup; the declaration, what the guard reads.
TCFuture<int> fg_CheckoutDestroyReassigned()
{
	auto Checkout = fg_BlockingActor();
	auto Destroy = co_await fg_AsyncDestroy(Checkout);
	Checkout = fg_BlockingActor(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Checkout', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is assigned here while the guard lives{{.*}}
	co_return {};
}

// What isn't a replacement (N1's closed list): a move out, in-place changes,
// a const use; and a replacement after the guard is cleared or before it is
// made.
TCFuture<int> fg_NotReplaced(TCActor<CTestActor> &o_Other)
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	o_Other = fg_Move(Actor); // C
	Actor.f_Assign(o_Other); // C
	Actor.f_Clear(); // C
	fg_UseConst(Actor); // C
	co_await fg_Work();
	Synchronize.f_Clear();
	Actor = fg_MakeActor(); // C
	co_return {};
}

// A replacement through a pointer to it, an explicit destructor call, and a
// lambda run by what runs what it is given.
TCFuture<int> fg_ReplacedThroughPointer()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto *pActor = &Actor;
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	*pActor = fg_MakeActor(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here{{.*}}
	co_return {};
}

TCFuture<int> fg_RemadeByDestructor()
{
	CResource Resource;
	auto Destroy = co_await fg_AsyncDestroy(Resource);
	Resource.~CResource(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Resource', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is remade here{{.*}}
	co_return {};
}

TCFuture<int> fg_ReplacedInCallSafe()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	co_await fg_CallSafe([&]() -> TCFuture<int> { Actor = fg_MakeActor(); co_return {}; }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'Actor', which the guard of 'fg_SynchronizeOnExit' reads when the scope ends, is assigned here{{.*}}
	co_return {};
}

// Replaced, then the frame can only end where the guard is already cleared.
TCFuture<int> fg_ReplacedThenCleared()
{
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await fg_SynchronizeOnExit(Actor);
	Actor.f_Assign(fg_MakeActor());
	Synchronize.f_Clear();
	co_await fg_Work();
	co_return {};
}

// What is given where the guard reads (N2): accepted, a by-value parameter, a
// local reference folded onto a local, a local given as its base; reported,
// a static, a global, an element, a dereference, a capture of an enclosing
// lambda, a structured binding.
TCActor<CTestActor> g_Actor;
struct CPair
{
	TCActor<CTestActor> m_First;
	TCActor<CTestActor> m_Second;
};

TCFuture<int> fg_GivenAccepted(TCActor<CTestActor> _Actor)
{
	TCActor<CTestActor> Local = fg_MakeActor();
	auto &Alias = Local;
	auto Synchronize0 = co_await fg_SynchronizeOnExit(_Actor); // C
	auto Synchronize1 = co_await fg_SynchronizeOnExit(Alias); // C
	co_return {};
}

TCFuture<int> fg_GivenReported(TCActor<CTestActor> *_pActor)
{
	static TCActor<CTestActor> s_Actor;
	TCActor<CTestActor> Actors[2];
	auto Synchronize0 = co_await fg_SynchronizeOnExit(s_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: {{.*}} but 's_Actor' is a static or global variable{{.*}}
	auto Synchronize1 = co_await fg_SynchronizeOnExit(g_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: {{.*}} but 'g_Actor' is a static or global variable{{.*}}
	auto Synchronize2 = co_await fg_SynchronizeOnExit(Actors[0]); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: {{.*}} but 'Actors[0]' is reached through a pointer, a reference or an element{{.*}}
	auto Synchronize3 = co_await fg_SynchronizeOnExit(*_pActor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: {{.*}} but '*_pActor' is reached through a pointer, a reference or an element{{.*}}
	auto [First, Second] = CPair{};
	auto Synchronize4 = co_await fg_SynchronizeOnExit(First); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: {{.*}} but 'First' is a structured binding or a capture{{.*}}
	TCActor<CTestActor> Captured = fg_MakeActor();
	co_await fg_CallSafe
		(
			[&]() -> TCFuture<int>
			{
				auto Synchronize5 = co_await fg_SynchronizeOnExit(Captured); // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: {{.*}} but 'Captured' is a structured binding or a capture{{.*}}
				co_return {};
			}
		)
	;
	co_return {};
}

// A member function declared so, and the future form kept: its awaiter must
// be awaited where it is made.
struct CHolder
{
	DMibReturnsAsyncDestroy auto f_OnExit(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor)
	{
		return fg_SynchronizeOnExit(_Actor); // C
	}
	DMibReturnsAsyncDestroy DMibResultEndsBeforeObject TCUnsafeFuture<CAsyncDestroyAwaiter> f_Init()
	{
		co_return fg_AsyncDestroyGeneric([this]() -> TCFuture<int> { co_return {}; }); // C
	}
};

TCFuture<int> fg_MemberDeclared()
{
	CHolder Holder;
	TCActor<CTestActor> Actor = fg_MakeActor();
	auto Synchronize = co_await Holder.f_OnExit(Actor); // C
	Actor = fg_MakeActor(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'Actor', which the guard of 'f_OnExit' reads when the scope ends, is assigned here{{.*}}
	auto Awaiter = co_await Holder.f_Init(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'f_Init' schedules the cleanup when it is co_awaited{{.*}}
	auto Guard = co_await co_await Holder.f_Init(); // C
	co_return {};
}

// The misuses at the declaration (§3.6).
template <typename t_CType>
struct TCIncompleteFunction;
struct CMisuses
{
	DMibReturnsAsyncDestroy CMisuses(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'CMisuses' is declared DMibReturnsAsyncDestroy, which on a constructor, a destructor, a conversion or an operator is a misuse{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter operator + (int) const; // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'operator+' is declared DMibReturnsAsyncDestroy, which on a constructor{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_Deleted() = delete; // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'f_Deleted' is declared DMibReturnsAsyncDestroy, but has no body of its own to verify{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_Two(DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fFirst, DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fSecond); // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'f_Two' declares several parameters DMibRunsAtScopeEnd, which is a misuse{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_NotCallable(DMibRunsAtScopeEnd int _Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_Value' is declared DMibRunsAtScopeEnd, but its type can't hold a callable{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_Pointer(DMibReadAtScopeEnd TCActor<CTestActor> *_pActor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_pActor' is declared DMibReadAtScopeEnd, but it is a pointer{{.*}}
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_RValue(DMibReadAtScopeEnd TCActor<CTestActor> &&_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_Actor' is declared DMibReadAtScopeEnd, but it is a parameter by rvalue reference{{.*}}
	void f_RunsWithout(DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fCleanup); // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_fCleanup' is declared DMibRunsAtScopeEnd, but 'f_RunsWithout' isn't declared to return an async destroy (DMibReturnsAsyncDestroy), so nothing runs it{{.*}}
	CAsyncDestroyAwaiter f_Later(TCActor<CTestActor> &_Actor);
	// A cleanup type that isn't complete in this translation unit can't be
	// told, as the framework's FUnitVoidFutureFunction where no one
	// instantiates it.
	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter f_Incomplete(DMibRunsAtScopeEnd TCIncompleteFunction<int> &&_fCleanup); // C
};
DMibReturnsAsyncDestroy CAsyncDestroyAwaiter CMisuses::f_Later(TCActor<CTestActor> &_Actor) // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'f_Later' is declared DMibReturnsAsyncDestroy here, but not where it is first declared{{.*}}
{
	return fg_AsyncDestroy(_Actor);
}

struct CBase
{
	DMibReturnsAsyncDestroy virtual CAsyncDestroyAwaiter f_OnExit(DMibReadAtScopeEnd TCActor<CTestActor> &_Actor);
};
struct CDerived : CBase
{
	CAsyncDestroyAwaiter f_OnExit(TCActor<CTestActor> &_Actor) override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'f_OnExit' and 'f_OnExit', which it overrides, aren't declared the same{{.*}}
};

DMibReturnsAsyncDestroy int g_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: DMibReturnsAsyncDestroy is written on a declaration it isn't for{{.*}}

void fg_Lambda()
{
	auto fOnExit = [](DMibReadAtScopeEnd TCActor<CTestActor> &_Actor) { return fg_SynchronizeOnExit(_Actor); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a lambda or one of its parameters is declared DMibReadAtScopeEnd, which on a lambda is a misuse{{.*}}
	(void)fOnExit;
}

}
