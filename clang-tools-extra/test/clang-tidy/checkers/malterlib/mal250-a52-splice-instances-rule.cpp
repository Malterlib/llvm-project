// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The rules over a coroutine whose resume callback has a `try` and is spliced at its registration and after two
// later suspensions (mal250-a52-splice-instances.cpp): an exception in the registration's copy goes to that copy's
// handler, which goes on after the registration, through what follows it. What is stored there is what the use
// after the later suspensions reads. (The lowering before gave that exception to the last copy's handler, which went
// on after the last suspension; these two shapes were judged alike before and after: the edges are pinned by the
// dump test.) Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
namespace NMib::NConcurrency
{
	struct CFutureCoroutineContext
	{
		void unhandled_exception();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
	};
	struct CResumeFuture
	{
		struct promise_type : CFutureCoroutineContext
		{
			CResumeFuture get_return_object();
			void return_void();
		};
	};
}
using namespace NMib::NConcurrency;
TCFuture<int> fg_Wait();
void fg_Check();
struct CData { int m_Value = 0; };
thread_local CData t_Data;
CData g_Data;
CResumeFuture fg_Right(CData *_pData)
{
	_pData = &t_Data;
	co_await fg_Wait();
	auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
		try { fg_Check(); } catch (...) { }
		return {};
	});
	_pData = &g_Data;
	co_await fg_Wait();
	co_await fg_Wait();
	_pData->m_Value = 1; // C
	co_return;
}
CResumeFuture fg_Wrong(CData *_pData)
{
	_pData = &g_Data;
	co_await fg_Wait();
	auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
		try { fg_Check(); } catch (...) { }
		return {};
	});
	_pData = &t_Data;
	co_await fg_Wait();
	co_await fg_Wait();
	_pData->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: '_pData' refers to thread-local data of the thread that ran before the suspension{{.*}}
	co_return;
}
