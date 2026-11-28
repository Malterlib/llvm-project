// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, keeps-function findings 1 and 2 (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
TCFuture<int> fg_Pause();
template <typename G> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(G _g) { return {}; }
// 1: a coroutine keeps its callable only by value, decided on the
// instantiation.
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_KeepsLater(F &&_f) // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'fg_KeepsLater' is declared to keep the callable it is given (DMibKeepsGivenFunction), but it is a coroutine that takes '_f' by reference{{.*}}
{
	co_await fg_Pause();
	co_return co_await fg_Keeps(fg_Move(_f));
}
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_KeepsByValue(F _f) // C
{
	co_await fg_Pause();
	co_return co_await fg_Keeps(fg_Move(_f));
}
void fg_Give()
{
	auto fClosure = []() -> TCFuture<int> { co_return 0; };
	(void)fg_KeepsLater(fClosure);
	(void)fg_KeepsByValue(fClosure);
}
// 2, stated, not a defect: an actor call whose target's parameter is declared
// so vouches in the verification, while a closure written into such a call
// directly is judged by the credit side's older actor-call rules.
struct CTarget : CActor
{
	template <typename F> TCFuture<int> f_Kept(DMibKeepsGivenFunction F _f) { return {}; }
};
template <class F>
TCFuture<int> fg_ToKept(TCActor<CTarget> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CTarget::f_Kept<F>, fg_Move(_f)); // C vouched in the verification
}
TCFuture<int> fg_Direct(TCActor<CTarget> const &_Actor, int _Value)
{
	auto fClosure = [_Value]() -> TCFuture<int> { co_await fg_Pause(); co_return _Value; };
	co_return co_await _Actor(&CTarget::f_Kept<decltype(fClosure)>, fg_Move(fClosure)); // W by the credit side's actor-call rules
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'TCActor'{{.*}}
}
