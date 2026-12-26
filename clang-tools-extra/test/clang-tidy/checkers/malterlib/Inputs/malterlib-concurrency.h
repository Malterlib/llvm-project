#pragma once

// A minimal model of the Malterlib concurrency API for the coroutine checks.

#define MAL250_CONCURRENCY_INCLUDED

// A parameter whose argument the function gives back (its result designates what the argument designates).
#ifndef DMibForwardsArgument
#define DMibForwardsArgument [[clang::annotate("malterlib-forwards-argument")]]
#endif

// The annotations of Mib/Core/TidyAnnotations that state what the checks can't
// see.
#define DMibRunsGivenFunction [[clang::annotate("malterlib-runs-given-function")]]
#define DMibKeepsArgument [[clang::annotate("malterlib-keeps-argument")]]
// A reference parameter of which only a copy is kept: nothing of the argument object, only what a copy of it can refer to.
#define DMibKeepsCopyOfArgument [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#define DMibResultHoldsCopyOfArgument [[clang::annotate("malterlib-result-holds-copy-of-argument")]]
// Kept in this member of the object, and in each other one that is named so; without it in every member whose type can hold it.
#define DMibKeepsArgumentIn(d_Member) DMibKeepsArgument [[clang::annotate("malterlib-keeps-argument-in", #d_Member)]]
#define DMibSharesStateWithArgument [[clang::annotate("malterlib-shares-state-with-argument")]]
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
// The function calls what it is given and, when that is a coroutine or gives a future, waits for it to finish before it
// returns (the test framework's f_ProcessAsyncCategory).
#define DMibRunsGivenFunctionToCompletion [[clang::annotate("malterlib-runs-given-function-to-completion")]]
// A member function of a result (a future, a bound actor call): it returns only after its object has completed.
#define DMibWaitsForCompletion [[clang::annotate("malterlib-waits-for-completion")]]
#define DMibSetByOwnClass [[clang::annotate("malterlib-set-by-own-class")]]
#define DMibSetInConstructor [[clang::annotate("malterlib-set-in-constructor")]]
// What is given to a function declared so loses the annotation of what it names, the explicit way to bind a non-const
// reference or pointer to an annotated declaration where the annotation isn't kept (fg_Unannotated).
#define DMibDropsAnnotation [[clang::annotate("malterlib-drops-annotation")]]
// The framework's delegated implementation of an actor (Malterlib_Concurrency_DistributedActor.h): the member that
// points to the actor, which the checks know by this macro.
#define DMibDelegatedActorImplementation(d_ThisType) d_ThisType *m_pThis;
// A pointer or reference parameter or data member that is the actor its function or object works for (a provisional
// name, Assignment 50 item 3).
#define DMibOwnActor [[clang::annotate("malterlib-own-actor")]]
// The annotations of MAL-250, none of them with -DMAL250_ANNOTATIONS_OFF: the
// differential against the build before that work, which runs the same
// inputs unannotated (round 358).
#ifdef MAL250_ANNOTATIONS_OFF
#define DMibKeepsGivenFunction
#define DMibStaticStorage
#define DMibIntrusiveLink
#define DMibIntrusiveCollection
#define DMibReturnsThreadLocal
#define DMibReturnsGivenThreadLocal
#else
#define DMibKeepsGivenFunction [[clang::annotate("malterlib-keeps-given-function")]]
#define DMibStaticStorage [[clang::annotate("malterlib-static-storage")]]
#define DMibIntrusiveLink [[clang::annotate("malterlib-intrusive-link")]]
#define DMibIntrusiveCollection [[clang::annotate("malterlib-intrusive-collection")]]
#define DMibReturnsThreadLocal [[clang::annotate("malterlib-returns-thread-local")]]
#define DMibReturnsGivenThreadLocal [[clang::annotate("malterlib-returns-given-thread-local")]]
#endif
// A test can make it nothing (-DMAL_UNANNOTATED, the twins of round 348).
#if defined(MAL_UNANNOTATED) || defined(MAL250_ANNOTATIONS_OFF)
#define DMibReturnsPart(...)
#define DMibReturnsReachable()
#define DMibReturnsPartOrStatic()
#else
#define DMibReturnsPart(...) [[clang::annotate("malterlib-returns-part", #__VA_ARGS__)]]
// What the function returns is reachable from what was given (through any members, raw pointers and references
// included): for lifetime only, never a part.
#define DMibReturnsReachable() [[clang::annotate("malterlib-returns-reachable")]]
// What the function returns is what was given, a part of it, or an object with static storage: for lifetime only.
#define DMibReturnsPartOrStatic() [[clang::annotate("malterlib-returns-part-or-static")]]
#endif
#define DMibKeepsThis [[clang::annotate("malterlib-keeps-this")]]
#define DMibDistinct [[clang::annotate("malterlib-distinct")]]
#define DMibReturnsNew [[clang::annotate("malterlib-returns-new")]]
// On a function whose result type has a promise: it is no coroutine.
#define DMibNotCoroutine [[clang::annotate("malterlib-not-coroutine")]]
#define DMibOwnedPart [[clang::annotate("malterlib-owned-part")]]
// On an intrusive collection held by value: what is linked in it belongs to the object.
#define DMibOwnsLinked [[clang::annotate("malterlib-owns-linked")]]
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
// On an owner's member function that gives up what the object owns (f_Detach).
#define DMibReleasesOwned [[clang::annotate("malterlib-releases-owned")]]
// An integer or pointer parameter of a conversion between integers and addresses whose origin the checks don't follow
// (fg_UncheckedAddress, fg_UncheckedInteger).
#define DMibUncheckedAddress [[clang::annotate("malterlib-unchecked-address")]]
// A parameter that is a reference or a pointer to a pointer that isn't const: what the function leaves in that pointer is
// a part of what it held when called (a parse step advancing a cursor).
#define DMibAdvancesWithin [[clang::annotate("malterlib-advances-within")]]

namespace std
{
	template <typename t_CPromise = void>
	struct coroutine_handle
	{
		static coroutine_handle from_address(void *) noexcept;
		void *address() const noexcept;
		template <typename t_COther>
		coroutine_handle(coroutine_handle<t_COther>) noexcept;
		coroutine_handle() noexcept;
	};

	template <typename t_CReturn, typename ...tp_CArgs>
	struct coroutine_traits
	{
		using promise_type = typename t_CReturn::promise_type;
	};

	struct suspend_never
	{
		bool await_ready() const noexcept { return true; }
		void await_suspend(coroutine_handle<>) const noexcept {}
		void await_resume() const noexcept {}
	};

	struct suspend_always
	{
		bool await_ready() const noexcept { return false; }
		void await_suspend(coroutine_handle<>) const noexcept {}
		void await_resume() const noexcept {}
	};

	template <typename t_CType>
	t_CType &&move(t_CType &_Value);
}

namespace NMib
{
	// As Malterlib's (Malterlib_Core_General.h): one forwarding overload.
	template <typename t_CType>
	__remove_reference_t(t_CType) &&fg_Move(t_CType &&_Value) noexcept
	{
		return static_cast<__remove_reference_t(t_CType) &&>(_Value);
	}

	// The object, without the annotation it is declared with: a non-const reference to it given on doesn't carry it.
	template <typename tf_CType>
	DMibDropsAnnotation tf_CType &fg_Unannotated(tf_CType &_Object)
	{
		return _Object;
	}

	template <typename t_CType, typename t_CNew>
	t_CType fg_Exchange(t_CType &_Value, t_CNew &&_New);

	template <typename t_CType>
	t_CType &&fg_Forward(__remove_reference_t(t_CType) &_Value) noexcept
	{
		return static_cast<t_CType &&>(_Value);
	}
	template <typename t_CType>
	t_CType &&fg_Forward(__remove_reference_t(t_CType) &&_Value) noexcept
	{
		return static_cast<t_CType &&>(_Value);
	}
}

namespace NMib::NStorage
{
	template <typename t_CType>
	struct TCSharedPointer;
}

namespace NMib::NConcurrency
{
	enum ECoroutineFlag
	{
		ECoroutineFlag_None = 0
		, ECoroutineFlag_AllowReferences = 1
		, ECoroutineFlag_CaptureExceptions = 2
	};

	// Like the library's, whose await_ready can't be seen to be ready, so the
	// await suspends.
	template <typename t_CType>
	struct TCAwaiter
	{
		bool await_ready() const noexcept;
		void await_suspend(std::coroutine_handle<>) const noexcept {}
		t_CType await_resume() const noexcept { return {}; }
	};
	using CAwaiter = TCAwaiter<int>;

	// Suspends, and resumes with an exception or a value, like awaiting a
	// future.
	struct CThrowingAwaiter
	{
		bool await_ready() const noexcept { return false; }
		void await_suspend(std::coroutine_handle<>) const noexcept {}
		int await_resume() const;
	};

	// As Malterlib's CInitialSuspend: whether the body starts in the call is a
	// flag of the call, told at run time.
	struct CInitialSuspend
	{
		bool await_ready() const noexcept { return m_bInitialReady; }
		void await_suspend(std::coroutine_handle<>) const noexcept {}
		void await_resume() const noexcept {}
		bool m_bInitialReady = true;
	};

	struct CCaptureExceptionsHelper;
	struct CCaptureExceptionScopeAwaiter;

	template <typename t_CType, ECoroutineFlag t_Flags>
	struct TCFutureWithFlags
	{
		struct CPromise
		{
			TCFutureWithFlags get_return_object();
			CInitialSuspend initial_suspend();
			std::suspend_never final_suspend() noexcept;
			// As TCFutureCoroutineContext: the value is forwarded, converted
			// to t_CType in the promise and stored in its promise data.
			struct CPromiseData
			{
				struct CStored
				{
					t_CType m_Value;
				};
				void f_SetResultNoReport(t_CType &&_Value)
				{
					m_pResult = new CStored{static_cast<t_CType &&>(_Value)};
				}
				CStored *m_pResult = nullptr;
			};
			template <typename tf_CReturnType>
			void return_value(tf_CReturnType &&_Value)
			{
				t_CType Converted(static_cast<tf_CReturnType &&>(_Value));
				m_pPromiseData->f_SetResultNoReport(static_cast<t_CType &&>(Converted));
			}
			void return_value(t_CType &&_Value)
			{
				m_pPromiseData->f_SetResultNoReport(static_cast<t_CType &&>(_Value));
			}
			CPromiseData *m_pPromiseData = nullptr;
			void unhandled_exception();
			CAwaiter await_transform(ECoroutineFlag);
			// As the library's: the transform of `co_await g_CaptureExceptions`
			// can't throw.
			CCaptureExceptionScopeAwaiter await_transform(CCaptureExceptionsHelper) noexcept;
			template <typename t_CAwaitable>
			t_CAwaitable &&await_transform(DMibForwardsArgument t_CAwaitable &&_Awaitable)
			{
				return static_cast<t_CAwaitable &&>(_Awaitable);
			}
		};

		TCAwaiter<t_CType> operator co_await () &&
		{
			return {};
		}

		t_CType f_CallSync() &&;
		t_CType f_CallSync(double _Timeout) &&;

		template <typename t_CMessage>
		TCFutureWithFlags operator % (t_CMessage const &) &&
		{
			return {};
		}
	};

	template <typename t_CType>
	struct TCFuture : TCFutureWithFlags<t_CType, ECoroutineFlag_None>
	{
		struct CPromise
		{
			TCFuture get_return_object();
			CInitialSuspend initial_suspend();
			std::suspend_never final_suspend() noexcept;
			// As TCFutureCoroutineContext: the value is forwarded, converted
			// to t_CType in the promise and stored in its promise data.
			struct CPromiseData
			{
				struct CStored
				{
					t_CType m_Value;
				};
				void f_SetResultNoReport(t_CType &&_Value)
				{
					m_pResult = new CStored{static_cast<t_CType &&>(_Value)};
				}
				CStored *m_pResult = nullptr;
			};
			template <typename tf_CReturnType>
			void return_value(tf_CReturnType &&_Value)
			{
				t_CType Converted(static_cast<tf_CReturnType &&>(_Value));
				m_pPromiseData->f_SetResultNoReport(static_cast<t_CType &&>(Converted));
			}
			void return_value(t_CType &&_Value)
			{
				m_pPromiseData->f_SetResultNoReport(static_cast<t_CType &&>(_Value));
			}
			CPromiseData *m_pPromiseData = nullptr;
			void unhandled_exception();
			CAwaiter await_transform(ECoroutineFlag);
			// As the library's: the transform of `co_await g_CaptureExceptions`
			// can't throw.
			CCaptureExceptionScopeAwaiter await_transform(CCaptureExceptionsHelper) noexcept;
			template <typename t_CAwaitable>
			t_CAwaitable &&await_transform(DMibForwardsArgument t_CAwaitable &&_Awaitable)
			{
				return static_cast<t_CAwaitable &&>(_Awaitable);
			}
		};

		TCAwaiter<t_CType> operator co_await () &&
		{
			return {};
		}

		t_CType f_CallSync() &&;
		t_CType f_CallSync(double _Timeout) &&;
		template <typename t_CRunLoop>
		t_CType f_CallSync(NStorage::TCSharedPointer<t_CRunLoop> const &_pRunLoop, double _Timeout = -1.0) &&;
		TCFuture f_Dispatch() &&;
		TCFuture f_Wrap() &&;
		TCFuture &&f_Move()
		{
			return static_cast<TCFuture &&>(*this);
		}
		// Gives itself back, made to be another future first.
		TCFuture &&f_ReplaceWith(TCFuture &&_Other)
		{
			*this = static_cast<TCFuture &&>(_Other);
			return static_cast<TCFuture &&>(*this);
		}

		template <typename t_CMessage>
		TCFuture operator % (t_CMessage const &) &&
		{
			return {};
		}
	};

	template <typename t_CType>
	using TCUnsafeFuture = TCFutureWithFlags<t_CType, ECoroutineFlag_AllowReferences>;
}

// Like the library's, whose futures have no promise_type of their own: the
// promise comes from the specializations of std::coroutine_traits.
namespace std
{
	template <typename t_CType, typename ...tp_CArgs>
	struct coroutine_traits<NMib::NConcurrency::TCFuture<t_CType>, tp_CArgs...>
	{
		using promise_type = typename NMib::NConcurrency::TCFuture<t_CType>::CPromise;
	};

	template <typename t_CType, NMib::NConcurrency::ECoroutineFlag t_Flags, typename ...tp_CArgs>
	struct coroutine_traits<NMib::NConcurrency::TCFutureWithFlags<t_CType, t_Flags>, tp_CArgs...>
	{
		using promise_type = typename NMib::NConcurrency::TCFutureWithFlags<t_CType, t_Flags>::CPromise;
	};
}

namespace NMib::NConcurrency
{

	template <typename t_CActor>
	struct TCActor;

	struct CDispatchHelperWithActor;

	struct CActor;

	struct CThisActor
	{
		template <typename t_FFunction>
		TCFuture<int> operator / (t_FFunction &&) const
		{
			return {};
		}

		operator TCActor<CActor> () const;

		template <typename t_FFunction, typename ...tp_CParams>
		TCFuture<int> f_Invoke(t_FFunction &&, tp_CParams &&...) const
		{
			return {};
		}
	};

	// What CActor::f_Dispatch runs, like a `TCFunctionMovable<void ()>`.
	struct CDispatchedFunction
	{
		template <typename t_FFunction>
		CDispatchedFunction(t_FFunction &&_fFunction);
		void operator ()();
	};

	struct CActor
	{
		// As the real one: it can't be copied, moved or assigned (round 334,
		// isFixedActorClass).
		CActor() = default;
		CActor(CActor const &) = delete;
		CActor &operator = (CActor const &) = delete;

		CThisActor self;

		template <typename t_CReturn, typename ...tp_CParams>
		t_CReturn f_DispatchWithReturn(int);
		TCFuture<int> f_Dispatch(CDispatchedFunction &&_fToDispatch);
	};

	struct CActorInternal
	{
	};

	struct CAllowUnsafeThis
	{
	};

	template <typename t_CActor = CActor>
	struct TCActor;

	// As Malterlib_Concurrency_BoundActorCall.h: what an actor call gives,
	// holding references to its arguments (t_bByValue false) or copies of
	// them (true), until it runs: awaited, called (f_Call), converted to a
	// future, or given on.
	template <typename t_CReturn, bool t_bByValue>
	struct [[nodiscard]] TCBoundActorCall
	{
		TCAwaiter<t_CReturn> operator co_await () &&
		{
			return {};
		}
		TCFuture<t_CReturn> f_Call() &&;
		operator TCFuture<t_CReturn> () &&;
		t_CReturn f_CallSync() &&;
		t_CReturn f_CallSync(double _Timeout) &&;
#ifdef MAL250_BOUND_CALL_COMPOSITION
		// As Malterlib's, for the tests that include
		// malterlib-bound-call-composition.h first (round 359): its f_Wrap
		// gives an object holding a pointer to it, its `%` a
		// TCFutureWithExceptionTransformer holding it by value, its `+` a
		// TCFuturePack holding both.
		struct CNoUnwrapAsyncResult
		{
			TCAwaiter<t_CReturn> operator co_await () &&;

			TCBoundActorCall *m_pWrapped;
		};
		CNoUnwrapAsyncResult f_Wrap() &&;
		template <typename t_CMessage>
		auto operator % (t_CMessage const &) && -> TCFutureWithExceptionTransformer<t_CReturn, TCBoundActorCall>;
		// As Malterlib's: of another bound call or of a future.
		template <typename tf_CReturn, bool tf_bByValue>
		auto operator + (TCBoundActorCall<tf_CReturn, tf_bByValue> &&_Other) && -> TCFuturePack<TCBoundActorCall, TCBoundActorCall<tf_CReturn, tf_bByValue>>;
		template <typename tf_CType>
		auto operator + (TCFuture<tf_CType> &&_Other) && -> TCFuturePack<TCBoundActorCall, TCFuture<tf_CType>>;
		template <typename tf_CRight>
		void operator > (tf_CRight &&_Right) &&;
#else
		// Not as Malterlib's: its f_Wrap gives an object holding a pointer
		// to it, its `%` a TCFutureWithExceptionTransformer holding it by
		// value, and its `+` a TCFuturePack. Those are declared as
		// Malterlib's under MAL250_BOUND_CALL_COMPOSITION
		// (malterlib-bound-call-composition.h, round 359); their names clash
		// with definitions of their own in runs-to-completion.cpp and
		// coroutine-reference-capture.cpp.
		TCFuture<t_CReturn> f_Wrap() &&;
		template <typename t_CMessage>
		TCFuture<t_CReturn> operator % (t_CMessage const &) &&
		{
			return {};
		}
#endif
		void f_DiscardResult() &&;
	};

	template <typename t_CActor = CActor>
	struct TCWeakActor
	{
		TCActor<t_CActor> f_Lock() const;
	};

	template <typename t_CActor>
	struct TCActor
	{
		TCActor() = default;
		TCWeakActor<t_CActor> f_Weak() const;
		template <typename t_COther>
		TCActor(TCActor<t_COther> const &_Other)
		{
			(void)_Other.f_Weak();
		}

		template <typename t_FFunction>
		TCFuture<int> operator / (t_FFunction &&) const
		{
			return {};
		}

		void f_Clear();
		void f_Assign(TCActor const &_Other);
		CDispatchHelperWithActor f_Dispatch() const;

		template <typename t_FFunction>
		TCFuture<int> f_Bind(t_FFunction &&) const
		{
			return {};
		}

		// As Malterlib declares them: the member function as the template
		// argument, called with exactly the arguments given
		// (cActorCallableWithFunctor).
		// They give a bound call, by reference, and f_BindByValue by value
		// (TCBoundActorCall).
		// Each, as Malterlib's, for an lvalue handle (`const &`) and an rvalue
		// one (`&&`).
		template <auto tf_fFunctionPointer, int tf_BindOptions = 0, typename ...tfp_CCallParams>
		TCBoundActorCall<int, false> f_Bind(tfp_CCallParams &&...) const &
		{
			return {};
		}
		template <auto tf_fFunctionPointer, int tf_BindOptions = 0, typename ...tfp_CCallParams>
		TCBoundActorCall<int, false> f_Bind(tfp_CCallParams &&...) &&
		{
			return {};
		}

		template <auto tf_fFunctionPointer, int tf_BindOptions = 0, typename ...tfp_CCallParams>
		TCBoundActorCall<int, true> f_BindByValue(tfp_CCallParams &&...) const &
		{
			return {};
		}
		template <auto tf_fFunctionPointer, int tf_BindOptions = 0, typename ...tfp_CCallParams>
		TCBoundActorCall<int, true> f_BindByValue(tfp_CCallParams &&...) &&
		{
			return {};
		}

		template <typename t_CMemberFunction, typename ...tp_CParams>
		TCBoundActorCall<int, false> operator () (t_CMemberFunction &&, tp_CParams &&...) const &
		{
			return {};
		}
		template <typename t_CMemberFunction, typename ...tp_CParams>
		TCBoundActorCall<int, false> operator () (t_CMemberFunction &&, tp_CParams &&...) &&
		{
			return {};
		}
	};

	template <typename tf_CActor>
	TCActor<tf_CActor> fg_ThisActor(tf_CActor const *_pActor);

	struct CBlockingActorCheckout
	{
	};
	CBlockingActorCheckout fg_BlockingActor();

	struct CDispatchHelperWithActor
	{
		template <typename t_FFunction>
		TCFuture<int> operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	struct CDispatchHelper
	{
		template <typename t_FFunction>
		TCFuture<int> operator / (t_FFunction &&) const
		{
			return {};
		}
		CDispatchHelperWithActor operator () (TCActor<> const &) const;
		CDispatchHelperWithActor operator () (CBlockingActorCheckout const &) const;
	};

	extern CDispatchHelper const &g_Dispatch;

	struct CConcurrentDispatchHelper
	{
		template <typename t_FFunction>
		TCFuture<int> operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	extern CConcurrentDispatchHelper const &g_ConcurrentDispatch;

	struct CSuspendNever
	{
		bool await_ready() const noexcept
		{
			return true;
		}
		void await_suspend(std::coroutine_handle<>) const noexcept
		{
		}
		void await_resume() const noexcept
		{
		}
	};

	struct CCaptureExceptionScope
	{
		~CCaptureExceptionScope();
	};

	struct CCaptureExceptionScopeAwaiter : public CSuspendNever
	{
		CCaptureExceptionScope await_resume() const noexcept;
	};

	struct CCaptureExceptionsHelper
	{
		CCaptureExceptionScopeAwaiter operator co_await () const noexcept;
	};
	extern CCaptureExceptionsHelper g_CaptureExceptions;

	struct CCoroutineTransferOwnershipAwaiter
	{
		bool await_ready() const noexcept;
		void await_suspend(std::coroutine_handle<>) const noexcept;
		void await_resume() const noexcept;
	};

	struct CCoroutineTransferOwnership
	{
		CCoroutineTransferOwnershipAwaiter operator co_await();
	};
	CCoroutineTransferOwnership fg_ContinueRunningOnActor(TCActor<> const &_Actor);
	CCoroutineTransferOwnership fg_ContinueRunningOnActor(CBlockingActorCheckout const &_Checkout);

	struct CAsyncDestroy
	{
		CAsyncDestroy(CAsyncDestroy &&);
		~CAsyncDestroy();
		void f_Clear();
		CAwaiter operator co_await () &&;
		CAwaiter f_Wrap() &&;
	};

	struct CAsyncDestroyAwaiter
	{
		bool await_ready() const noexcept;
		void await_suspend(std::coroutine_handle<>) const noexcept;
		CAsyncDestroy await_resume() noexcept;
	};

	struct CActorSubscription
	{
	};

	struct CActorSubscriptionHelperWithActor
	{
		template <typename t_FCleanup>
		CActorSubscription operator / (t_FCleanup &&) const;
	};

	struct CActorSubscriptionHelper
	{
		template <typename t_FCleanup>
		CActorSubscription operator / (t_FCleanup &&) const;
		CActorSubscriptionHelperWithActor operator () (TCActor<> const &_Actor) const;
	};

	struct CBlockingActorSubscriptionHelper
	{
		template <typename t_FCleanup>
		CActorSubscription operator / (t_FCleanup &&) const;
	};

	extern CActorSubscriptionHelper const &g_ActorSubscription;
	extern CBlockingActorSubscriptionHelper const &g_BlockingActorSubscription;

	template <typename t_FDestroy>
	CAsyncDestroyAwaiter fg_AsyncDestroy(t_FDestroy &&_fDestroy)
	{
		return {};
	}

	template <typename t_FDestroy>
	CAsyncDestroyAwaiter fg_AsyncDestroyByValue(t_FDestroy _fDestroy)
	{
		return {};
	}

	// Like the library, which keeps a reference to the object until it is
	// awaited and gives it back by an rvalue reference, for a variable to be
	// made of it.
	template <typename t_CThis>
	struct TCMoveThis
	{
		TCMoveThis(t_CThis _This) : mp_This(static_cast<t_CThis>(_This)) {}
		bool await_ready() const noexcept { return true; }
		void await_suspend(std::coroutine_handle<>) const noexcept {}
		t_CThis await_resume() const noexcept;
		t_CThis mp_This;
	};

	template <typename t_CThis>
	TCMoveThis<t_CThis &&> fg_MoveThis(t_CThis &_This)
	{
		return TCMoveThis<t_CThis &&>(fg_Move(_This));
	}

	template <typename t_FCallable>
	DMibRunsGivenFunction TCFuture<int> fg_CallSafe(t_FCallable &&_fCallable)
	{
		return {};
	}

	template <typename t_FCallable, typename t_CParam>
	DMibRunsGivenFunction TCFuture<int> fg_CallSafe(t_FCallable &&_fCallable, t_CParam &&_Param)
	{
		return {};
	}

	template <typename t_FFunction>
	TCFuture<int> fg_Dispatch(t_FFunction &&_fFunction)
	{
		return {};
	}

	template <typename t_FFunction>
	TCFuture<int> fg_Dispatch(TCActor<> const &_Actor, t_FFunction &&_fFunction)
	{
		return {};
	}

	template <typename t_FFunction>
	TCFuture<int> fg_ConcurrentDispatch(t_FFunction &&_fFunction)
	{
		return {};
	}

	template <typename t_FFunction>
	TCFuture<int> fg_CallSafeDispatched(t_FFunction &&_fFunction)
	{
		return {};
	}

	template <typename t_FFunction>
	TCFuture<int> fg_CallSafeDispatchedOn(TCActor<> const &_Actor, t_FFunction &&_fFunction)
	{
		return {};
	}
}

namespace NMib::NStorage
{
	template <typename t_CType>
	struct TCSharedPointer
	{
		TCSharedPointer();
		TCSharedPointer(t_CType *_pObject);
		template <typename t_CAllocator>
		TCSharedPointer(t_CType *_pObject, t_CAllocator &&_Allocator);
		template <typename t_COther>
		TCSharedPointer(TCSharedPointer<t_COther> const &_pOther);
		~TCSharedPointer();
		t_CType *operator -> () const;
		t_CType &operator * () const;
		t_CType *f_Detach();
		t_CType *f_Get() const;
		TCSharedPointer<t_CType const> f_ShareAsConst() const;
		void f_Clear();
		bool operator == (TCSharedPointer const &_pOther) const noexcept;
		bool operator == (decltype(nullptr)) const noexcept;
	};

	template <typename t_CType>
	struct TCWeakPointer
	{
		TCWeakPointer();
		TCWeakPointer(t_CType *_pObject);
	};
}

namespace NMib::NFunction
{
	template <typename t_CSignature>
	struct TCFunction;

	// What clears a function object is in a base of it, as in Malterlib.
	struct CFunctionImplementation
	{
		void f_Clear();
	};

	template <typename t_CReturn, typename ...tp_CParams>
	struct TCFunction<t_CReturn (tp_CParams...)> : CFunctionImplementation
	{
		TCFunction();
		template <typename t_FFunction>
		TCFunction(t_FFunction &&_fFunction)
		{
		}
		template <typename t_FFunction>
		TCFunction &operator = (t_FFunction &&_fFunction)
		{
			mp_pFunction = new auto(_fFunction);
			return *this;
		}
		t_CReturn operator () (tp_CParams...) const;
		explicit operator bool () const;
		bool f_IsEmpty() const;

		void *mp_pFunction = nullptr;
	};
}

namespace NMib
{
	template <typename t_CType>
	t_CType *fg_Explicit(t_CType *_pObject)
	{
		return _pObject;
	}

	template <typename t_CType>
	NStorage::TCSharedPointer<t_CType> fg_ToSharedPointer(t_CType &&_Object)
	{
		return {};
	}
}

namespace NMib
{
	struct COnScopeExit
	{
		~COnScopeExit();
		void operator () ();
		void f_Clear();
		void f_ClearFunctor();
	};

	struct COnScopeExitHelper
	{
		template <typename t_FFunction>
		COnScopeExit operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	extern COnScopeExitHelper const &g_OnScopeExit;

	// The function form of g_OnScopeExit, which makes the same guard.
	template <typename t_FFunction>
	COnScopeExit fg_OnScopeExit(t_FFunction &&_fFunction);

	// Runs the callback when it is destroyed, also while an exception
	// unwinds.
	struct COnScopeExitHelperWithException
	{
		template <typename t_FFunction>
		COnScopeExit operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	extern COnScopeExitHelperWithException const &g_OnScopeExitWithException;

	// Runs the callback when it is destroyed, and catches what it throws.
	struct COnScopeExitCatchHelper
	{
		template <typename t_FFunction>
		COnScopeExit operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	extern COnScopeExitCatchHelper const &g_OnScopeExitCatch;

	// Makes a shared pointer to the guard, which runs the callback when the
	// last one is released.
	struct COnScopeExitSharedHelper
	{
		template <typename t_FFunction>
		NStorage::TCSharedPointer<COnScopeExit> operator / (t_FFunction &&) const
		{
			return {};
		}
	};

	extern COnScopeExitSharedHelper const &g_OnScopeExitShared;
}

namespace NMib::NConcurrency
{
	// The callback runs on the actor, by default the current one, through a
	// weak actor functor.
	TCFuture<int> fg_RegisterTimer(double _Period, NFunction::TCFunction<TCFuture<int> ()> &&_fCallback, TCActor<> const &_Actor = TCActor<>());
	TCFuture<int> fg_OneshotTimerAbortable(double _Period, NFunction::TCFunction<TCFuture<int> ()> &&_fCallback, TCActor<> const &_Actor = TCActor<>());

	// Dispatches the callback, when the scope exit runs, to the actor given,
	// or to the actor that is current where it is made.
	struct COnScopeExitShared
	{
		~COnScopeExitShared();
	};

	struct COnScopeExitActorHelperWithActor
	{
		template <typename tf_FOnScopeExit>
		COnScopeExitShared operator / (tf_FOnScopeExit &&_fOnExitFunctor) &&
		{
			return {};
		}
	};

	struct COnScopeExitActorHelper
	{
		template <typename tf_FOnScopeExit>
		COnScopeExitShared operator / (tf_FOnScopeExit &&_fOnExitFunctor) const
		{
			return {};
		}

		COnScopeExitActorHelperWithActor operator () (TCActor<> const &_Actor) const;
	};

	extern COnScopeExitActorHelper const &g_OnScopeExitActor;
}

using namespace NMib;
using namespace NMib::NConcurrency;
using namespace NMib::NStorage;
using namespace NMib::NFunction;

// The link an entry of an intrusive collection holds (DMibIntrusiveLink),
// which the intrusive form of DMibActorEntriesOf requires (round 327).
struct DMibIntrusiveLink CIntrusiveTestLink
{
	void *m_pNext = nullptr;
	void *m_pPrevious = nullptr;
};
