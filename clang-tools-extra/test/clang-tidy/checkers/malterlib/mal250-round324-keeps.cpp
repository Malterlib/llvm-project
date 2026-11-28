// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324, keeps-function findings 1-3 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;

// 1: a listed name is judged by its name first in the verification too,
// whatever it is declared with.
struct CDispatcher
{
	template <class F> TCFuture<int> f_DispatchWithReturn(int, DMibKeepsGivenFunction F _f);
};
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_GivesSecond(F _f)
{
	CDispatcher D;
	return D.f_DispatchWithReturn(1, _f); // W by name only its first argument is credited
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'fg_GivesSecond' is declared to keep the callable it is given{{.*}}
}
inline TCFuture<int> g_Second = fg_GivesSecond([]() -> TCFuture<int> { co_return 0; });
namespace NDestroy
{
	template <typename t_CObject, typename t_FDestroy>
	TCFuture<int> fg_AsyncDestroy(DMibKeepsGivenFunction t_CObject &&_Object, t_FDestroy &&_fDestroy);
}
struct CObject {};
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_GivesDestroy(F _f)
{
	CObject Object;
	return NDestroy::fg_AsyncDestroy(Object, fg_Move(_f)); // C by name every argument is credited
}
inline TCFuture<int> g_Destroy = fg_GivesDestroy([]() -> TCFuture<int> { co_return 0; });

// 2: an operator of a listed class, by the class name of its object.
struct CTestCategoryScope
{
	template <typename tf_CFunction>
	TCFuture<int> operator % (tf_CFunction &&_fCategory);
};
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_InCategory(F _f)
{
	CTestCategoryScope Scope;
	return Scope % fg_Move(_f); // C
}
inline TCFuture<int> g_Category = fg_InCategory([]() -> TCFuture<int> { co_return 0; });

// 3: whether a parameter can hold a callable is decided on the instantiation:
// TCFunction's call operator is in a partial specialization.
template <class R> DMibKeepsGivenFunction TCFuture<R> fg_Dependent(NMib::NFunction::TCFunction<TCFuture<R> ()> _f) // C
{
	co_return co_await _f();
}
inline TCFuture<int> g_Dependent = fg_Dependent<int>([]() -> TCFuture<int> { co_return 0; });
void fg_GiveDependent(int _n)
{
	auto fClosure = [_n]() -> TCFuture<int> { co_await fg_Dependent<int>([]() -> TCFuture<int> { co_return 0; }); co_return _n; };
	(void)fg_Dependent<int>(fClosure); // C credited on the instantiation
}

// Entries-of 4 and thread-local 2 by the shared declaration rule: an explicit
// specialization annotated only on a later declaration of its own.
using FCallback = NMib::NFunction::TCFunction<TCFuture<int> ()>;
template <class F> TCFuture<int> fg_Spec(F _f);
template <> TCFuture<int> fg_Spec<FCallback>(FCallback _f);
template <> DMibKeepsGivenFunction TCFuture<int> fg_Spec<FCallback>(FCallback _f) { return _f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_Spec<NMib::NFunction::TCFunction<NMib::NConcurrency::TCF{{.*}}
