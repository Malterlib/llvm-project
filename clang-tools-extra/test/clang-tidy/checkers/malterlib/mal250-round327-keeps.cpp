// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 327, keeps-function findings 1 and 2 (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
namespace NR327
{
	// An actor class named CActor, as Malterlib's, with the listed
	// f_DispatchWithReturn: the function it runs first, then what it forwards.
	struct CActor : ::CActor
	{
		template <typename t_FFunction, typename ...tp_CParams>
		TCFuture<int> f_DispatchWithReturn(t_FFunction _fFunction, tp_CParams ..._Params);
	};
}
struct CRun { TCFuture<int> operator ()(); };
// 1: only the function it runs, not a forwarded argument.
template <class F>
TCFuture<int> fg_Runs(TCActor<NR327::CActor> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&NR327::CActor::f_DispatchWithReturn<F>, fg_Move(_f)); // C the function it runs
}
template <class F>
TCFuture<int> fg_Forwards(TCActor<NR327::CActor> const &_Actor, CRun _Run, DMibKeepsGivenFunction F _f)
{
	return _Actor(&NR327::CActor::f_DispatchWithReturn<CRun, F>, _Run, fg_Move(_f)); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'fg_Forwards' is declared to keep the callable it is given{{.*}}
}
inline TCFuture<int> g_Runs = fg_Runs(TCActor<NR327::CActor>(), []() -> TCFuture<int> { co_return 0; });
inline TCFuture<int> g_Forwards = fg_Forwards(TCActor<NR327::CActor>(), CRun(), []() -> TCFuture<int> { co_return 0; });
// 2: C2 needs the callable itself, not a pointer to it.
DMibKeepsGivenFunction TCFuture<int> fg_ThroughPointer(DMibKeepsGivenFunction CRun *_pf)
{
	co_return co_await _pf->operator()(); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_ThroughPointer' is declared to keep the callable it is given{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_ByValue(DMibKeepsGivenFunction CRun _f)
{
	co_return co_await _f.operator()(); // C
}
