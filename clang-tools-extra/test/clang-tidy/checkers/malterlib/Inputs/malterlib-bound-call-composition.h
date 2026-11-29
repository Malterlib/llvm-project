#pragma once

// As Malterlib composes a bound actor call (Malterlib_Concurrency_
// BoundActorCall.h, Malterlib_Concurrency_Promise.h and
// Malterlib_Concurrency_ActorCallHelpers.h), for the tests of the rule that
// KEPT follows the bound call into every object that holds or can refer to
// it (round 359): its `%` gives a TCFutureWithExceptionTransformer holding
// it by value, its `+` a TCFuturePack holding both, its f_Wrap a
// CNoUnwrapAsyncResult holding a pointer to it. The shared header's
// TCBoundActorCall declares them so under MAL250_BOUND_CALL_COMPOSITION,
// which only this header defines, so include it before the shared headers;
// every other test keeps the shared header's own forms.
#ifdef MAL250_CONCURRENCY_INCLUDED
#error "Include malterlib-bound-call-composition.h before malterlib-concurrency.h"
#endif
#define MAL250_BOUND_CALL_COMPOSITION

namespace NMib::NConcurrency
{
	template <typename t_CReturn, typename t_CFutureLike>
	struct TCFutureWithExceptionTransformer;
	template <typename ...tp_CFutures>
	struct TCFuturePack;
}

#include "malterlib-concurrency.h"

namespace NMib::NConcurrency
{
	template <typename t_CReturn, typename t_CFutureLike>
	struct [[nodiscard]] TCFutureWithExceptionTransformer
	{
		struct CNoUnwrapAsyncResult
		{
			TCAwaiter<t_CReturn> operator co_await () &&;

			TCFutureWithExceptionTransformer *m_pWrapped;
		};

		TCFutureWithExceptionTransformer(t_CFutureLike &&_Future);

		template <typename tf_CRight>
		void operator > (tf_CRight &&_Right) &&;

		TCAwaiter<t_CReturn> operator co_await () &&;
		CNoUnwrapAsyncResult f_Wrap() &&;

		TCFuture<t_CReturn> f_Dispatch() &&;

		t_CFutureLike m_Future;
	};

	// Malterlib's holds an NStorage::TCTuple of them.
	template <typename ...tp_CFutures>
	struct TCFuturePackStorage
	{
	};

	template <typename t_CFirst, typename ...tp_CFutures>
	struct TCFuturePackStorage<t_CFirst, tp_CFutures...>
	{
		t_CFirst m_First;
		TCFuturePackStorage<tp_CFutures...> m_Rest;
	};

	template <typename ...tp_CFutures>
	struct [[nodiscard]] TCFuturePack
	{
		struct CNoUnwrapAsyncResult
		{
			TCAwaiter<int> operator co_await () &&;

			TCFuturePack *m_pWrapped;
		};

		template <typename tf_CType>
		TCFuturePack<tp_CFutures..., TCFuture<tf_CType>> operator + (TCFuture<tf_CType> &&_Future) &&;

		template <typename tf_CRight>
		void operator > (tf_CRight &&_Right) &&;

		CNoUnwrapAsyncResult f_Wrap() &&;

		TCAwaiter<int> operator co_await () &&;

		TCFuturePackStorage<tp_CFutures...> m_Futures;
	};
}
