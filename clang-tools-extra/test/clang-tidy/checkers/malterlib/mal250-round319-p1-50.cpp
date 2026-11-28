// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-50 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CA;
extern CA *g_pA;
struct CLiveAwaiter
{
	bool await_ready() const noexcept;
	void await_suspend(std::coroutine_handle<>) noexcept;
	int const *await_resume() noexcept;
};
struct CTask
{
	struct promise_type
	{
		CTask get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_value(int _Value);
		void unhandled_exception();
		CLiveAwaiter await_transform(TCFuture<int const *> &&_Future);
		template <typename T> T &&await_transform(T &&_Other) { return static_cast<T &&>(_Other); }
	};
};
struct CA : CActor
{
	TCFuture<int const *> fp_Find()
	{
		co_return &mp_Fixed[0];
	}
	CTask f_Transformed()
	{
		int const *p = co_await fp_Find();
		co_await fg_Suspend();
		co_return *p; // W (await_transform gives another pointer)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Plain()
	{
		int const *p = co_await fp_Find();
		co_await fg_Suspend();
		co_return *p; // W (VERIFY-GRAMMAR E: the co_return isn't followed)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int const *> fp_FindLive()
	{
		co_return &mp_Live[0];
	}
	CTask f_LiveControl()
	{
		int const *p = co_await fp_FindLive();
		co_await fg_Suspend();
		co_return *p; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	std::vector<int> mp_Live;
};
