// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, keeps-function findings 1-3: the verification asks the credit
// side's whole decision for a call, and whether a parameter can hold a
// callable doesn't depend on what the translation unit instantiates (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;

// 1: an actor call drops the callable when the function it calls holds it
// itself and isn't a coroutine.
struct CForwarder : CActor
{
	template <typename t_FCallback>
	TCFuture<int> f_Forward(t_FCallback _fCallback)
	{
		return _fCallback();
	}
	template <typename t_FCallback>
	TCFuture<int> f_ForwardCoroutine(t_FCallback _fCallback)
	{
		co_return co_await _fCallback();
	}
};
template <class F>
TCFuture<int> fg_ToActor(TCActor<CForwarder> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CForwarder::f_Forward<F>, fg_Move(_f)); // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'fg_ToActor' is declared to keep the callable it is given (D{{.*}}
}
template <class F>
TCFuture<int> fg_ToActorCoroutine(TCActor<CForwarder> const &_Actor, DMibKeepsGivenFunction F _f)
{
	return _Actor(&CForwarder::f_ForwardCoroutine<F>, fg_Move(_f)); // W (round 326: C1 by declaration only, a coroutine target's body never vouches) its frame keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_ToActorCoroutine' is declared to keep the callable it is{{.*}}
}
inline TCFuture<int> g_ToActor = fg_ToActor(TCActor<CForwarder>(), []() -> TCFuture<int> { co_return 0; });
inline TCFuture<int> g_ToActorCoroutine = fg_ToActorCoroutine(TCActor<CForwarder>(), []() -> TCFuture<int> { co_return 0; });

// 2: assigned to an object of a listed class through its operator =, an
// escape on the credit side unless that operator is declared to keep it.
struct CTestCategoryScope
{
	template <typename tf_CFunction>
	CTestCategoryScope &operator = (tf_CFunction &&_fCategory);
};
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_Assigned(F _f)
{
	CTestCategoryScope Scope;
	Scope = fg_Move(_f); // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_Assigned' is declared to keep the callable it is given ({{.*}}
	co_return 0;
}
inline TCFuture<int> g_Assigned = fg_Assigned([]() -> TCFuture<int> { co_return 0; });

// 3: a specialization nothing instantiates holds a callable by its
// template's partial specialization.
template <typename t_FSignature> struct TCMyFunction;
template <typename t_CReturn> struct TCMyFunction<t_CReturn ()>
{
	t_CReturn operator ()();
};
DMibKeepsGivenFunction TCFuture<int> fg_RunLater(TCMyFunction<TCFuture<int> ()> _f); // C (reported by 089697b9a0c8)
struct CNotCallable {};
DMibKeepsGivenFunction TCFuture<int> fg_NothingToKeep(CNotCallable _Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fg_NothingToKeep' is declared to keep the callable it is gi{{.*}}
// Through a base that depends on the template's parameters, like
// TCFunctionMovable's TCFunction, whose call operator is in a partial
// specialization, also given to a constructor of a class declared so.
template <typename t_FSignature> struct TCMyMovable : TCMyFunction<t_FSignature> {};
DMibKeepsGivenFunction TCFuture<int> fg_RunMovable(TCMyMovable<TCFuture<int> ()> _f); // C
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_IntoState(F &&_f)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'fg_IntoState' is declared to keep the callable it is given {{.*}}
{
	struct DMibKeepsGivenFunction CState
	{
		CState(F &&_fGiven);
	};
	auto pState = new CState(NMib::fg_Forward<F>(_f)); // C
	(void)pState;
	co_return 0;
}
inline TCFuture<int> g_IntoState = fg_IntoState(TCMyMovable<TCFuture<int> ()>());
