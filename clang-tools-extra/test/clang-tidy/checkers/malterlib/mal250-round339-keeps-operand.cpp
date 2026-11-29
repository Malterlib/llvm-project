// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 339, keeps-function findings 1 and 2: the class-form rule applies
// only where the class form covers the function; DMibKeepsGivenFunction on
// an operator's object operand is a misuse that keeps nothing; for a
// non-member operator template whose first parameter's type is dependent,
// "none or several" is decided on the instantiation (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> pause();
void detach(TCFuture<int>);
using FRun = NMib::NFunction::TCFunction<TCFuture<int> ()>;
FRun g_Stored;
struct CScope {};
TCFuture<int> operator % (DMibKeepsGivenFunction CScope const &_Scope, FRun _f); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_Scope' is declared to be the callable 'operator%' keeps (DMibKeepsGivenFunction), but it{{.*}}
TCFuture<int> operator % (CScope &_Scope, FRun _f);
struct CSelf
{
	TCFuture<int> f_Run(DMibKeepsGivenFunction this CSelf const &_Self, FRun _f, FRun _g); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_Self' is declared to be the callable 'f_Run' keeps (DMibKeepsGivenFunction), but it is t{{.*}}
	TCFuture<int> f_Plain(this CSelf const &_Self, FRun _f, FRun _g);
	TCFuture<int> f_Kept(this CSelf const &_Self, DMibKeepsGivenFunction FRun _f, FRun _g); // C
};
TCFuture<int> operator ^ (DMibKeepsGivenFunction CScope const &_Scope, FRun _f) // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_Scope' is declared to be the callable 'operator^' keeps (DMibKeepsGivenFunction), but it{{.*}}
{
	g_Stored = _f; // C nothing is kept, nothing verified
	return {};
}
void test(int n)
{
	auto f = [n]() -> TCFuture<int> { co_await pause(); co_return n; };
	CScope const Scope;
	CScope Mutable;
	CSelf Self;
	detach(Scope % f); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'C{{.*}}
	detach(Mutable % f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'C{{.*}}
	detach(Self.f_Run(f, f)); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'f{{.*}}
	detach(Self.f_Plain(f, f)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'f{{.*}}
	detach(Self.f_Kept(f, f)); // W only _g, also at 0303f031ecec
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'f{{.*}}
}
// A generic non-member operator: "none or several" on the instantiation.
struct CTarget {};
template <class L, class R> DMibKeepsGivenFunction TCFuture<int> operator | (L const &_l, R _r) { co_return co_await _r(); } // C (reported by 0303f031ecec)
template <class L, class R> DMibKeepsGivenFunction TCFuture<int> operator & (L _l, R _r) { co_return co_await _r(); } // W instantiated with a function pointer first: two parameters that can hold a callable
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'operator&' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has{{.*}}
void fg_Generic(int n)
{
	auto f = [n]() -> TCFuture<int> { co_await pause(); co_return n; };
	detach(CTarget() | f);
	detach(&pause & f); // W f isn't kept by it
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to a {{.*}}
}
