// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, keeps-function finding 1, C1(e) amended: an actor call into a
// target parameter declared kept, and the listed f_DispatchWithReturn,
// vouches only when the bound call is a temporary of its full expression or
// copies its arguments (f_BindByValue). A bound call returned as itself, or
// kept in a local of its type, holds a reference to the keeper's own
// parameter and lets it go; returned from a future-returning function it is
// converted there, which runs it while the parameter is alive (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
struct CCallable { TCFuture<int> operator () () const; };
struct CRunner : CActor
{
	TCFuture<int> f_Run(DMibKeepsGivenFunction CCallable _f);
};
auto fg_Later(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { auto Call = _Actor(&CRunner::f_Run, fg_Move(_f)); return Call; } // W (not reported by 37a5e3e01ef3): kept in a local and returned as itself
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'fg_Later' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here {{.*}}
auto fg_LaterReturned(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Run, _f); } // W (not reported by 37a5e3e01ef3): returned as the bound call itself
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'fg_LaterReturned' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let {{.*}}
TCFuture<int> fg_LaterFuture(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { TCFuture<int> Call = _Actor(&CRunner::f_Run, fg_Move(_f)); return Call; } // C: converted to a future in its full expression
TCFuture<int> fg_LaterReturnedFuture(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Run, _f); } // C: returned from a future-returning function, converted there
TCFuture<int> fg_Awaited(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { co_return co_await _Actor(&CRunner::f_Run, fg_Move(_f)); } // C: awaited in place
auto fg_ByValue(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor.f_BindByValue<&CRunner::f_Run>(_f); } // C (reported by 37a5e3e01ef3): f_BindByValue copies it
