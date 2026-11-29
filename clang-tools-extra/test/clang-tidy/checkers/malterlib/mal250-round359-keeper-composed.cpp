// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 359, held item 4 decided, list C: C1(e) vouches only for a bound
// call that is a temporary of its full expression, and KEPT follows it into
// every object that holds or can refer to it, as Malterlib composes it
// (malterlib-bound-call-composition.h). Returned in a transformer, a pack
// or a wrapper, it holds a reference to the keeper's own parameter and lets
// it go; dispatched or awaited it runs while the parameter is alive (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-bound-call-composition.h"
struct CCallable { TCFuture<int> operator () () const; };
struct CRunner : CActor
{
	TCFuture<int> f_Kept(DMibKeepsGivenFunction CCallable _f);
};
auto fg_LaterComposed(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Kept, fg_Move(_f)) % "Failed"; } // W (not reported by f9e5b751093e): returned in the transformer
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_LaterComposed' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}
TCFuture<int> fg_Dispatched(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return (_Actor(&CRunner::f_Kept, fg_Move(_f)) % "Failed").f_Dispatch(); } // C: dispatched in its full expression
TCFuture<int> fg_AwaitedComposed(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { co_return co_await (_Actor(&CRunner::f_Kept, fg_Move(_f)) % "Failed"); } // C: awaited
auto fg_LaterPack(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Kept, fg_Move(_f)) + _Actor(&CRunner::f_Kept, CCallable()); } // W (not reported by f9e5b751093e): returned in a pack
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'fg_LaterPack' is declared to keep the callable it is given (DMibKeepsGivenFunction), but {{.*}}
auto fg_LaterWrapped(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Kept, fg_Move(_f)).f_Wrap(); } // W (not reported by f9e5b751093e): returned by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'fg_LaterWrapped' is declared to keep the callable it is given (DMibKeepsGivenFunction), b{{.*}}
auto fg_ByValueComposed(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor.f_BindByValue<&CRunner::f_Kept>(_f) % "Failed"; } // C: f_BindByValue copies it
