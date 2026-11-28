// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, keeps-function findings 1 and 2: one routine answers which
// parameters are kept, for the function form and the class form, a
// parameter pack never; the "none or several" report is given on the
// instantiation also when the template has a separate definition (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"

using NMib::fg_Move;
TCFuture<int> fg_Suspend();
struct CRun { TCFuture<int> operator () () const; };
template <typename F> struct TCWrap : F {};
template <typename F>
struct DMibKeepsGivenFunction TCKeeper
{
	template <typename ...tp_CArgs>
	TCKeeper(F _f, tp_CArgs &&..._Args) {}
	template <typename ...tp_CArgs>
	TCFuture<int> operator () (tp_CArgs &&..._Args) { return {}; }
};
void fg_Pack(int _n)
{
	auto fClosure = [_n]() -> TCFuture<int> { co_await fg_Suspend(); co_return _n; };
	TCKeeper<CRun> Keeper(CRun{}, fClosure); // W (not reported by 71f421aa469d) given to the pack
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	(void)Keeper(fClosure); // W (not reported by 71f421aa469d) given to the pack
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	TCKeeper<decltype(fClosure)> Kept(fClosure); // C the kept parameter
}

// C1(b): a kept parameter handed into the pack isn't vouched for.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_HandsToPack(F _f)
{
	TCKeeper<CRun> Keeper(CRun{}, fg_Move(_f)); // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fg_HandsToPack' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let{{.*}}
	co_return 0;
}
inline TCFuture<int> g_Hands = fg_HandsToPack(CRun());

// Keeps 2: a separate definition, and an out-of-line member of a class template.
template <typename F, typename G>
DMibKeepsGivenFunction TCFuture<int> fg_Separate(F _f, TCWrap<G> _w);
template <typename F, typename G>
TCFuture<int> fg_Separate(F _f, TCWrap<G> _w) // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'fg_Separate<CRun, CRun>' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has 2 p{{.*}}
{
	co_return co_await _f();
}
inline TCFuture<int> g_Separate = fg_Separate(CRun(), TCWrap<CRun>());
template <typename T>
struct TCOutOfLine
{
	template <typename F, typename G>
	DMibKeepsGivenFunction TCFuture<int> f_Two(F _f, TCWrap<G> _w);
};
template <typename T>
template <typename F, typename G>
TCFuture<int> TCOutOfLine<T>::f_Two(F _f, TCWrap<G> _w) // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'f_Two<CRun, CRun>' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has 2 p{{.*}}
{
	co_return co_await _f();
}
inline TCFuture<int> g_OutOfLine = TCOutOfLine<int>().f_Two(CRun(), TCWrap<CRun>());
