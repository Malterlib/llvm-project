// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local closure called from a coroutine closure that is awaited where it is called (p95), or from a closure given to a call
// awaited there: that closure has finished before the function goes on, so the local closure stays in place, and with it what it
// captures (a by-value parameter of the coroutine, which lives in its frame). It is right to report the captures when the
// coroutine closure isn't awaited, is kept, or when the local closure is kept in its body. (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib;
using namespace NMib::NConcurrency;
struct CName { int f_Value() const; };
struct CStates { void f_Remove(CName const &_Name); bool f_IsEmpty() const; };
inline void *g_pKept;
inline TCFuture<int> *g_pFuture;
TCFuture<int> fg_Wait();
TCFuture<int> fg_RunBefore(DMibRunsGivenFunctionBeforeCompletion NFunction::TCFunction<int ()> &&_f);
TCFuture<int> fg_Append(CName _FileName, CStates &o_States)
{
	auto fFailed = [&] { o_States.f_Remove(_FileName); }; // C
	co_await
		(
			[&]() -> TCUnsafeFuture<int>
			{
				co_await fg_Wait();
				if (o_States.f_IsEmpty())
					fFailed();
				co_return 1;
			}
		)()
	;
	co_return 0;
}
TCFuture<int> fg_NamedCoroutine(CName _FileName, CStates &o_States)
{
	auto fFailed = [&] { o_States.f_Remove(_FileName); }; // C
	auto fRun = [&]() -> TCUnsafeFuture<int> { fFailed(); co_return 1; };
	co_await fRun();
	co_return co_await fRun();
}
TCFuture<int> fg_Dispatched(CName _FileName, CStates &o_States)
{
	auto fFailed = [&]() -> int { o_States.f_Remove(_FileName); return 1; }; // C
	co_return co_await fg_RunBefore([&] { return fFailed(); });
}
TCFuture<int> fg_NotAwaited(CName _FileName, CStates &o_States)
{
	auto fFailed = [&] { o_States.f_Remove(_FileName); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_FileName' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closur{{.*}}
	auto Future = [&]() -> TCUnsafeFuture<int> { co_await fg_Wait(); fFailed(); co_return 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fFailed' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure {{.*}}
	co_return 0;
}
TCFuture<int> fg_NamedNotAwaited(CName _FileName, CStates &o_States)
{
	auto fFailed = [&] { o_States.f_Remove(_FileName); }; // W: one call of the coroutine closure isn't awaited
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_FileName' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closur{{.*}}
	auto fRun = [&]() -> TCUnsafeFuture<int> { fFailed(); co_return 1; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'fFailed' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure {{.*}}
	co_await fRun();
	auto Future = fRun();
	co_return 0;
}
TCFuture<int> fg_KeptInBody(CName _FileName, CStates &o_States)
{
	auto fFailed = [&] { o_States.f_Remove(_FileName); }; // W: its address is kept in the coroutine's body
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_FileName' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closur{{.*}}
	co_return co_await [&]() -> TCUnsafeFuture<int> { g_pKept = (void *)&fFailed; co_return 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fFailed' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure {{.*}}
}
// A coroutine closure that gives itself away by its explicit object parameter isn't only awaited where it is called.
template <typename tf_F> void fg_KeepFunction(tf_F &&_f) { static tf_F s_f = static_cast<tf_F &&>(_f); (void)s_f; }
TCFuture<int> fg_GivesItself(CStates const &_States)
{
	auto fRun = [&](this auto &&_fSelf, int _n) -> TCUnsafeFuture<int> { if (_n) fg_KeepFunction(_fSelf); co_return _States.f_IsEmpty(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_States' is given by reference to const, which callers trust not to be kept beyond the call, but what it desi{{.*}}
	co_return co_await fRun(1);
}
TCFuture<int> fg_CallsItself(CStates const &_States)
{
	auto fRun = [&](this auto &&_fSelf, int _n) -> TCUnsafeFuture<int> { if (_n) co_return co_await _fSelf(_n - 1); co_return _States.f_IsEmpty(); }; // C
	co_return co_await fRun(1);
}
