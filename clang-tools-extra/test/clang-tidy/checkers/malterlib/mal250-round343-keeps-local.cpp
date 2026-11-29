// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.SafeCallees: '-fg_CallSafe'}}" -- -I %S/Inputs

// Round 343, keeps-function finding 1: a name vouches in a keeper's body only
// when it is on the shared SafeCallees list AND on the verifying check's own
// effective list: a check-local removal stops it vouching (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-concurrency.h"
struct CRun { TCFuture<int> operator () () const; };
TCFuture<int> fg_Pause();
void fg_Detach(TCFuture<int>);
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeper(F _f)
{
	return fg_CallSafe(_f); // W (not reported by cc714de033be): fg_CallSafe is removed from this check's list
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_Keeper' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
}
void fg_Test(int _n)
{
	auto fRun = [_n]() -> TCFuture<int> { co_await fg_Pause(); co_return _n; };
	fg_Detach(fg_CallSafe(fRun)); // W removed here
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the closure of a lambda coroutine that uses its captures after a suspension is given to 'f{{.*}}
	fg_Detach(fg_Keeper(fRun)); // C credited by the keeper's declaration
}
