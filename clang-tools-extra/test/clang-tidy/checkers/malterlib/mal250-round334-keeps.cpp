// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, keeps-function findings 1-3 (no code change): the class form of
// DMibKeepsGivenFunction is an axiom about objects of the class (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct DMibKeepsGivenFunction CKeeper
{
	CKeeper(CKeeper &&) = default;
	TCFuture<int> operator () () const;
	TCFuture<int> f_Run();
};
template <typename F> struct DMibKeepsGivenFunction TCKeeper
{
	TCKeeper(F _f) {}
	TCFuture<int> f_Run() { return {}; }
};
struct CRun { TCFuture<int> operator () () const; };
DMibKeepsGivenFunction TCFuture<int> fg_M(CKeeper _f)
{
	CKeeper Local(fg_Move(_f)); // W: a copy or move constructor of the class copies a keeper and doesn't vouch for a kept parameter of that class (C1(b), round 334)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_M' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can{{.*}}
	co_return co_await Local();
}
DMibKeepsGivenFunction TCFuture<int> fg_N(CRun _f)
{
	TCKeeper<CRun> Local(fg_Move(_f)); // C: the class form is an axiom about objects, C1(b) vouches wherever the keeper object lives (round 334)
	return Local.f_Run();
}
DMibKeepsGivenFunction TCFuture<int> fg_O(CKeeper _f)
{
	return CKeeper(fg_Move(_f)).f_Run(); // W: a move constructor of the class doesn't vouch (C1(b), round 334)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_O' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can{{.*}}
}
