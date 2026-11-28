// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326, keeps-function findings 1 and 2: C1 vouches by declaration
// only, never by the credit side's leniencies for closures (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;

// 1: an operator only of a class declared so or still listed.
struct CRunNow
{
	template <typename F> TCFuture<int> operator / (F &&_f);
};
struct DMibKeepsGivenFunction CKeepingRunner
{
	template <typename F> TCFuture<int> operator / (F &&_f);
};
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_Slash(F _f)
{
	return CRunNow() / fg_Move(_f); // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_Slash' is declared to keep the callable it is given{{.*}}
}
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_SlashKept(F _f)
{
	return CKeepingRunner() / fg_Move(_f); // C a class declared so
}
inline TCFuture<int> g_Slash = fg_Slash([]() -> TCFuture<int> { co_return 0; });
inline TCFuture<int> g_SlashKept = fg_SlashKept([]() -> TCFuture<int> { co_return 0; });

// 2: an actor call only when the target's receiving parameter is declared so.
struct CTarget : CActor
{
	template <typename F> TCFuture<int> f_Kept(DMibKeepsGivenFunction F _f);
	template <typename F> TCFuture<int> f_Coroutine(F _f) { co_return co_await _f(); }
	TCFuture<int> f_Converted(NMib::NFunction::TCFunction<TCFuture<int> ()> _f);
};
template <class F>
TCFuture<int> fg_ToKept(TCActor<CTarget> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CTarget::f_Kept<F>, fg_Move(_f)); // C
}
template <class F>
TCFuture<int> fg_ToCoroutine(TCActor<CTarget> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CTarget::f_Coroutine<F>, fg_Move(_f)); // W (not reported by 6d2991ef8181) its body doesn't vouch
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'fg_ToCoroutine' is declared to keep the callable it is given{{.*}}
}
template <class F>
TCFuture<int> fg_ToConverted(TCActor<CTarget> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CTarget::f_Converted, fg_Move(_f)); // W (not reported by 6d2991ef8181) another type doesn't vouch
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fg_ToConverted' is declared to keep the callable it is given{{.*}}
}
inline TCFuture<int> g_ToKept = fg_ToKept(TCActor<CTarget>(), []() -> TCFuture<int> { co_return 0; });
inline TCFuture<int> g_ToCoroutine = fg_ToCoroutine(TCActor<CTarget>(), []() -> TCFuture<int> { co_return 0; });
inline TCFuture<int> g_ToConverted = fg_ToConverted(TCActor<CTarget>(), []() -> TCFuture<int> { co_return 0; });
