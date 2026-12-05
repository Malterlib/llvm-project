#pragma once

// The async destroy API as Malterlib declares it (Concurrency/Source/Actor/
// Malterlib_Concurrency_AsyncDestroy.{h,hpp,cpp}), with the annotations the
// framework would declare (DMibReturnsAsyncDestroy, DMibReadAtScopeEnd,
// DMibRunsAtScopeEnd), on the lit model of the concurrency API. In NReal so
// that it doesn't clash with the model's own simplified fg_AsyncDestroy;
// the bodies are the framework's, on the model's types. The primitives that
// make the awaiter themselves keep a NOLINT that says so.

#include "malterlib-concurrency.h"

// A test can make them nothing (-DMAL_UNANNOTATED): the same code without the
// annotations is checked as before them.
#if defined(MAL_UNANNOTATED)
#define DMibReturnsAsyncDestroy
#define DMibReadAtScopeEnd
#define DMibRunsAtScopeEnd
#else
#define DMibReturnsAsyncDestroy [[clang::annotate("malterlib-returns-async-destroy")]]
#define DMibReadAtScopeEnd [[clang::annotate("malterlib-read-at-scope-end")]]
#define DMibRunsAtScopeEnd [[clang::annotate("malterlib-runs-at-scope-end")]]
#endif
#ifndef DMibResultEndsBeforeObject
#if defined(MAL_UNANNOTATED)
#define DMibResultEndsBeforeObject
#else
#define DMibResultEndsBeforeObject [[clang::annotate("malterlib-result-ends-before-object")]]
#endif
#endif

namespace NReal
{
	using namespace NMib;
	using namespace NMib::NConcurrency;

	template <typename t_FDestroy>
	struct [[nodiscard("You need to store the async destroy in an variable")]] TCAsyncDestroy
	{
		template <typename tf_FDestroy>
		TCAsyncDestroy(tf_FDestroy &&_fDestroy, void *_pCoroutineContext)
			requires (!__is_reference(t_FDestroy))
			: mp_fDestroy(fg_Forward<tf_FDestroy>(_fDestroy))
		{
		}

		template <typename tf_FDestroy>
		TCAsyncDestroy(tf_FDestroy &&_fDestroy, void *_pCoroutineContext)
			requires (__is_reference(t_FDestroy))
			: mp_fDestroy(_fDestroy)
		{
		}

		TCAsyncDestroy(TCAsyncDestroy &&_Other);
		~TCAsyncDestroy();

		void f_Clear();
		CAwaiter operator co_await () &&;
		CAwaiter f_Wrap() &&;

	private:
		t_FDestroy mp_fDestroy;
	};

	template <typename t_FDestroy, typename t_FDestroyFinal>
	struct [[nodiscard("You need to co_await the async destroy")]] TCAsyncDestroyAwaiter
	{
		// Only for the lit model's futures, whose await_resume value-initializes
		// what they give (the real one has none).
		TCAsyncDestroyAwaiter() requires (!__is_reference(t_FDestroy)) = default;

		template <typename tf_FDestroy>
		TCAsyncDestroyAwaiter(tf_FDestroy &&_fDestroy)
			requires (!__is_reference(t_FDestroy))
			: mp_fDestroy(fg_Forward<tf_FDestroy>(_fDestroy))
		{
		}

		template <typename tf_FDestroy>
		TCAsyncDestroyAwaiter(tf_FDestroy &&_fDestroy)
			requires (__is_reference(t_FDestroy))
			: mp_fDestroy(_fDestroy)
		{
		}

		TCAsyncDestroyAwaiter(TCAsyncDestroyAwaiter &&_Other);
		~TCAsyncDestroyAwaiter();

		bool await_ready() const noexcept
		{
			return false;
		}
		bool await_suspend(std::coroutine_handle<>) noexcept
		{
			return false;
		}
		TCAsyncDestroy<t_FDestroyFinal> await_resume() noexcept
		{
			return {fg_Move(mp_fDestroy), nullptr};
		}

	private:
		t_FDestroy mp_fDestroy;
	};

	using FUnitVoidFutureFunction = NFunction::TCFunction<TCFuture<int> ()>;
	using CAsyncDestroy = TCAsyncDestroy<FUnitVoidFutureFunction>;
	using CAsyncDestroyAwaiter = TCAsyncDestroyAwaiter<FUnitVoidFutureFunction, FUnitVoidFutureFunction>;

	// An actor subscription: an owner of what it destroys.
	struct CSubscriptionTarget
	{
		TCFuture<int> f_Destroy();
	};
	struct CActorSubscription
	{
		CActorSubscription();
		CActorSubscription(decltype(nullptr));
		CActorSubscription(CActorSubscription &&);
		CActorSubscription &operator = (CActorSubscription &&);
		~CActorSubscription();
		explicit operator bool () const;
		CSubscriptionTarget *operator -> () const;
	};

	// A checkout of a blocking actor, which it holds until it is released.
	struct CBlockingActorCheckout
	{
		CBlockingActorCheckout(CBlockingActorCheckout &&);
		CBlockingActorCheckout &operator = (CBlockingActorCheckout &&);
		~CBlockingActorCheckout();
		TCFuture<int> f_SynchronizeAndRelease() &&;
		TCActor<CActor> f_Actor() const;
	};
	CBlockingActorCheckout fg_BlockingActor();

	DMibReturnsAsyncDestroy TCAsyncDestroyAwaiter<FUnitVoidFutureFunction, FUnitVoidFutureFunction> fg_AsyncDestroy(CActorSubscription &&_ToDestroy);

	DMibReturnsAsyncDestroy CAsyncDestroyAwaiter fg_AsyncDestroyGeneric(DMibRunsAtScopeEnd FUnitVoidFutureFunction &&_fDestroy);

	namespace NPrivate
	{
		TCFuture<int> fg_SynchronizeWithActor(TCActor<> const &_Actor);
		void fg_AsyncDestroyLogErrorHelper(int _Result);
	}

	// The framework's requires clause (no sham or direct-call holder) has no
	// counterpart in the model.
	template <typename tf_CActor>
	DMibReturnsAsyncDestroy auto fg_SynchronizeOnExit(DMibReadAtScopeEnd TCActor<tf_CActor> &_Actor);

	DMibReturnsAsyncDestroy inline auto fg_AsyncDestroy(DMibReadAtScopeEnd CBlockingActorCheckout &_Checkout);
	DMibReturnsAsyncDestroy inline auto fg_SynchronizeOnExit(DMibReadAtScopeEnd CBlockingActorCheckout &_Checkout);

	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyByValue(DMibRunsAtScopeEnd tf_FDestroy &&_fDestroy)
		requires requires { _fDestroy(); }
	{
		using FDestroy = __remove_cvref(tf_FDestroy);
		return TCAsyncDestroyAwaiter<FDestroy, FDestroy>(fg_Forward<tf_FDestroy>(_fDestroy)); // NOLINT(malterlib-async-destroy): makes the awaiter
	}

	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroy(DMibRunsAtScopeEnd tf_FDestroy &&_fDestroy)
		requires requires { _fDestroy(); }
	{
		using FDestroy = __remove_cvref(tf_FDestroy);
		return TCAsyncDestroyAwaiter<FDestroy &, FDestroy>(fg_Forward<tf_FDestroy>(_fDestroy)); // NOLINT(malterlib-async-destroy): makes the awaiter
	}

	template <typename tf_FDestroy>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyLogError(DMibRunsAtScopeEnd tf_FDestroy &&_fDestroy)
		requires requires { _fDestroy(); }
	{
		return fg_AsyncDestroyByValue
			(
				[fDestroy = fg_Forward<tf_FDestroy>(_fDestroy)]() mutable -> TCFuture<int>
				{
					NPrivate::fg_AsyncDestroyLogErrorHelper(co_await fg_CallSafe(fg_Move(fDestroy)).f_Wrap());
					co_return {};
				}
			)
		;
	}

	// An object with its own f_Destroy, by reference: the cleanup moves it out
	// when the scope ends.
	template <typename tf_CToCleanup>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroy(DMibReadAtScopeEnd tf_CToCleanup &_ToDestroy)
		requires requires { fg_Move(_ToDestroy).f_Destroy(); }
	{
		return fg_AsyncDestroyByValue
			(
				[pToDestroy = &_ToDestroy]() -> TCUnsafeFuture<int>
				{
					auto ToDestroy = fg_Move(*pToDestroy);
					co_await fg_Move(ToDestroy).f_Destroy();
					co_return {};
				}
			)
		;
	}

	// A pointer to an object with f_Destroy, copied.
	template <typename tf_CToCleanup>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroy(tf_CToCleanup &&_pToDestroy)
		requires requires { fg_Move(*_pToDestroy).f_Destroy(); }
	{
		return fg_AsyncDestroyByValue
			(
				[pToDestroy = fg_Forward<tf_CToCleanup>(_pToDestroy)]() mutable -> TCFuture<int>
				{
					auto pToDestroyCoroutine = fg_Move(pToDestroy);
					co_await fg_Move(*pToDestroyCoroutine).f_Destroy();
					co_return {};
				}
			)
		;
	}

	template <typename tf_CToCleanup>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyLogError(DMibReadAtScopeEnd tf_CToCleanup &_ToDestroy)
		requires requires { fg_Move(_ToDestroy).f_Destroy(); }
	{
		return fg_AsyncDestroyByValue
			(
				[pToDestroy = &_ToDestroy]() -> TCUnsafeFuture<int>
				{
					auto ToDestroy = fg_Move(*pToDestroy);
					NPrivate::fg_AsyncDestroyLogErrorHelper(co_await fg_Move(ToDestroy).f_Destroy().f_Wrap());
					co_return {};
				}
			)
		;
	}

	template <typename tf_CToCleanup>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyLogError(tf_CToCleanup &&_pToDestroy)
		requires requires { fg_Move(*_pToDestroy).f_Destroy(); }
	{
		return fg_AsyncDestroyByValue
			(
				[pToDestroy = _pToDestroy]() -> TCFuture<int>
				{
					auto pToDestroyCoroutine = fg_Move(pToDestroy);
					NPrivate::fg_AsyncDestroyLogErrorHelper(co_await fg_Move(*pToDestroyCoroutine).f_Destroy().f_Wrap());
					co_return {};
				}
			)
		;
	}

	// An actor handle by reference: the awaiter and the guard refer to the
	// caller's handle, whose actor is destroyed when the scope ends.
	template <typename tf_CActor>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroy(DMibReadAtScopeEnd TCActor<tf_CActor> &_ToDestroy)
	{
		return TCAsyncDestroyAwaiter<TCActor<tf_CActor> &, TCActor<tf_CActor> &>(_ToDestroy); // NOLINT(malterlib-async-destroy): makes the awaiter
	}

	template <typename tf_CActor>
	DMibReturnsAsyncDestroy auto fg_AsyncDestroyByValue(TCActor<tf_CActor> &_ToDestroy)
	{
		return TCAsyncDestroyAwaiter<TCActor<tf_CActor>, TCActor<tf_CActor>>(_ToDestroy); // NOLINT(malterlib-async-destroy): makes the awaiter
	}

	// The guard queues a synchronizing call on the actor the handle holds when
	// the scope ends, reading the caller's handle then.
	template <typename tf_CActor>
	auto fg_SynchronizeOnExit(TCActor<tf_CActor> &_Actor)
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

	// Return the release future directly; the guard holds the caller's
	// checkout and moves it out when the scope ends.
	inline auto fg_AsyncDestroy(CBlockingActorCheckout &_Checkout)
	{
		return fg_AsyncDestroyByValue
			(
				[pCheckout = &_Checkout]() -> TCFuture<int>
				{
					return fg_Move(*pCheckout).f_SynchronizeAndRelease();
				}
			)
		;
	}

	inline auto fg_SynchronizeOnExit(CBlockingActorCheckout &_Checkout)
	{
		return fg_AsyncDestroy(_Checkout);
	}

	// Of Malterlib_Concurrency_AsyncDestroy.cpp.
	inline CAsyncDestroyAwaiter fg_AsyncDestroyGeneric(FUnitVoidFutureFunction &&_fDestroy)
	{
		return fg_Move(_fDestroy); // NOLINT(malterlib-async-destroy): makes the awaiter
	}

	inline TCAsyncDestroyAwaiter<FUnitVoidFutureFunction, FUnitVoidFutureFunction> fg_AsyncDestroy(CActorSubscription &&_ToDestroy)
	{
		// Qualified: argument-dependent lookup of the function type also finds
		// the model's own fg_AsyncDestroyByValue.
		return NReal::fg_AsyncDestroyByValue
			(
				FUnitVoidFutureFunction
				(
					[ToDestroy = fg_Move(_ToDestroy)]() mutable -> TCFuture<int>
					{
						if (ToDestroy)
							co_await fg_Exchange(ToDestroy, nullptr)->f_Destroy();
						co_return {};
					}
				)
			)
		;
	}

	// What the tests use.
	struct CResource
	{
		TCFuture<int> f_Destroy();
		int m_Value = 0;
	};

	struct CTestActor : CActor
	{
		int m_Value = 0;
	};

	TCActor<CTestActor> fg_MakeActor();
	TCFuture<int> fg_Work();
	TCFuture<int> fg_Synchronize(TCActor<> const &_Actor);
	void fg_Use(TCActor<CTestActor> &_Actor);
	void fg_UseConst(TCActor<CTestActor> const &_Actor);
	void fg_Keep(CAsyncDestroy &&_Guard);
	template <typename t_CType>
	void fg_Swap(t_CType &_Left, t_CType &_Right);
}
