// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, keeps-function finding 1: the object operand of an operator is
// never a kept parameter, also an explicit object parameter (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"

using NMib::fg_Move;
struct DMibKeepsGivenFunction CScopeExplicit
{
	TCFuture<int> operator () () const;
	TCFuture<int> operator % (this CScopeExplicit _Self, int _Value);
	CScopeExplicit &operator = (this CScopeExplicit &_Self, CScopeExplicit const &_Other);
};
struct DMibKeepsGivenFunction CScopeImplicit
{
	TCFuture<int> operator () () const;
	TCFuture<int> operator % (int _Value);
};
DMibKeepsGivenFunction TCFuture<int> fg_Explicit(CScopeExplicit _f)
{
	return fg_Move(_f) % 1; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Explicit' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_Assigned(CScopeExplicit _f)
{
	_f = CScopeExplicit(); // W (not reported by d4c2d57ed50d) assigned over by an explicit-object operator =
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_Assigned' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go{{.*}}
	return {};
}
DMibKeepsGivenFunction TCFuture<int> fg_Implicit(CScopeImplicit _f)
{
	return fg_Move(_f) % 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Implicit' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go{{.*}}
}
