// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'f_Invoke'}}" -- -I %S/Inputs

// Round 322, keeps-function findings 1-6 (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"

using NMib::fg_Move;
struct CRun { TCFuture<int> operator () () const; };
template <typename F> TCFuture<int> fg_Drops(F _f) { return {}; }
template <typename T, typename F> void fg_Store(T, F) {}

// 1: a coroutine lambda isn't called in place: a use in it is a closure that leaves.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_CoroutineLambda(F _f)
{
	auto Future = [&]() -> TCFuture<int> { co_return co_await _f(); }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_CoroutineLambda' is declared to keep the callable it is g{{.*}}
	(void)fg_Drops(fg_Move(Future));
	co_return 0;
}

// 4: a generic lambda called in place: the specialization its call names is lowered where it is called, and the use in
// it is reported there.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_GenericLambda(F _f)
{
	[&](auto _Value) { fg_Store(_Value, _f); }(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fg_GenericLambda' is declared to keep the callable it is giv{{.*}}
	co_return co_await _f(); // C
}

// 2: on a lambda or its parameter, a misuse, credited nowhere.
TCFuture<int> fg_Suspend();
void fg_LambdaParameter(int _n)
{
	auto fKeeper = [](DMibKeepsGivenFunction auto _f) -> TCFuture<int> { co_return 0; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a lambda or one of its parameters is declared to keep the ca{{.*}}
	auto fClosure = [_n]() -> TCFuture<int> { co_await fg_Suspend(); co_return _n; };
	(void)fKeeper(fClosure); // W not credited
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
}

// 3: an override keeps the same parameter as what it overrides.
struct CBase
{
	virtual TCFuture<int> f_Run(DMibKeepsGivenFunction CRun _fA, CRun _fB);
};
struct CDerived : CBase
{
	TCFuture<int> f_Run(CRun _fA, DMibKeepsGivenFunction CRun _fB) override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'f_Run' isn't declared to keep the callable it is given (DMibK{{.*}}
};

// 5: a still-listed name vouches only in the position the credit side credits.
struct CSelf { template <typename P, typename F> TCFuture<int> f_Invoke(P, F); };
void fg_Drop(CRun);
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Listed(F _f, CSelf _Self)
{
	return _Self.f_Invoke(&fg_Drop, fg_Move(_f)); // W not the first argument of f_Invoke
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'fg_Listed' is declared to keep the callable it is given (DMi{{.*}}
}

// 6: the parameter form follows the first declaration and the explicit specialization rules.
TCFuture<int> fg_Later(CRun _f);
TCFuture<int> fg_Later(DMibKeepsGivenFunction CRun _f) { return fg_Drops(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a parameter of 'fg_Later' is declared to be the callable it k{{.*}}
template <typename F> TCFuture<int> fg_Kept(DMibKeepsGivenFunction F _f) { co_return co_await _f(); }
template <> TCFuture<int> fg_Kept<CRun>(CRun _f) { return fg_Drops(_f); } // C not declared so itself: not verified, not credited

void fg_Instantiate(CRun _Run, CSelf _Self)
{
	(void)fg_CoroutineLambda(_Run);
	(void)fg_GenericLambda(_Run);
	(void)fg_Listed(_Run, _Self);
}
