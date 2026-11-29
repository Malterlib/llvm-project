// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 358, keeps-function finding 1: an actor call the argument binder
// can't bind (a target not written `&C::f`, not a member of an actor class,
// or that can't be told) vouches for NOTHING under list C: the name rule of
// TCActor and its forms never applies to an actor call (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-concurrency.h"
struct CCallable { TCFuture<int> operator () () const; };
struct CMixin
{
	TCFuture<int> f_Mixed(DMibKeepsGivenFunction CCallable _f);
};
struct CRunner : CActor, CMixin
{
	TCFuture<int> f_Run(DMibKeepsGivenFunction CCallable _f);
};
TCFuture<int> fg_Conditional(TCActor<CRunner> _Actor, bool _b, DMibKeepsGivenFunction CCallable _f) { return _Actor(_b ? &CRunner::f_Run : &CRunner::f_Run, fg_Move(_f)); } // W (not reported by f9e5b751093e): a conditional over two member pointers
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'fg_Conditional' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go{{.*}}
TCFuture<int> fg_Local(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { auto pRun = &CRunner::f_Run; return _Actor(pRun, fg_Move(_f)); } // W (not reported by f9e5b751093e): a local member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'fg_Local' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here {{.*}}
TCFuture<int> fg_LocalKept(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { auto pRun = &CRunner::f_Run; auto Call = _Actor(pRun, fg_Move(_f)); co_return co_await fg_Move(Call); } // W (not reported by f9e5b751093e): a local member pointer, the call kept
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'fg_LocalKept' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go h{{.*}}
TCFuture<int> fg_Mixin(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Mixed, fg_Move(_f)); } // W (not reported by f9e5b751093e): a member of a base that isn't an actor
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'fg_Mixin' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here {{.*}}
TCFuture<int> fg_Direct(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Run, fg_Move(_f)); } // C: the target written `&C::f`, resolved
TCFuture<int> fg_Bind(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { co_return co_await _Actor.f_Bind<&CRunner::f_Run>(fg_Move(_f)); } // C: f_Bind, resolved
