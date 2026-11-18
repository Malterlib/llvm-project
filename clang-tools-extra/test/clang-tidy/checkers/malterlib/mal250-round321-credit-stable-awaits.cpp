// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C17 and C18 of the members that never change: an await_transform that makes its parameter another future, a promise that discards the child future (lines marked // W must warn, // C must stay clean)
#include "mal250-round319-stable.h"
using FFuture = TCFuture<int const *>;
struct CA;
// C17: an await_transform that makes its parameter another future.
template <bool t_bRebind>
struct TCTask
{
	struct promise_type
	{
		CA &m_Actor;
		promise_type(CA &_Actor) : m_Actor(_Actor) {}
		TCTask get_return_object();
		std::suspend_never initial_suspend();
		std::suspend_never final_suspend() noexcept;
		void unhandled_exception();
		void return_value(int);
		FFuture &&await_transform(FFuture &&_Future);
		TCFuture<int> &&await_transform(TCFuture<int> &&_Future) { return static_cast<TCFuture<int> &&>(_Future); }
		FFuture m_Replacement;
	};
};
// C18: a promise that discards the child future.
struct CDiscarding
{
	struct promise_type
	{
		CDiscarding get_return_object();
		std::suspend_never initial_suspend();
		std::suspend_never final_suspend() noexcept;
		void unhandled_exception();
		void return_value(int);
		TCFuture<int> await_transform(TCFuture<int> &&_Child)
		{
			fs_Discard(static_cast<TCFuture<int> &&>(_Child));
			return fg_Suspend();
		}
		static void fs_Discard(TCFuture<int>);
	};
};
struct CA : CActor
{
	std::vector<int> const m_Fixed;
	std::vector<int> m_Changing;
	FFuture f_Stable() { co_return &m_Fixed[0]; }
	FFuture f_Transient() { co_return &m_Changing[0]; }
	TCTask<true> f_Rebound()
	{
		auto p = co_await f_Stable();
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCTask<false> f_Passed()
	{
		auto p = co_await f_Stable();
		co_await fg_Suspend();
		co_return *p; // W (gives back another future, which it isn't seen to be given)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	CDiscarding f_Discarded()
	{
		co_return co_await [this]() -> TCFuture<int>
			{
				auto p = &m_Fixed[0];
				co_await fg_Suspend();
				co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
			}();
	}
	TCFuture<int> f_Awaited()
	{
		co_return co_await [this]() -> TCFuture<int>
			{
				auto p = &m_Fixed[0];
				co_await fg_Suspend();
				co_return *p; // C
			}();
	}
};
template <bool t_bRebind>
FFuture &&TCTask<t_bRebind>::promise_type::await_transform(FFuture &&_Future)
{
	if constexpr (t_bRebind)
	{
		_Future = m_Actor.f_Transient();
		return static_cast<FFuture &&>(_Future);
	}
	else
	{
		m_Replacement = m_Actor.f_Transient();
		return static_cast<FFuture &&>(m_Replacement);
	}
}
