// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The result side of "runs to completion" (D30): a member function of a result declared DMibWaitsForCompletion returns only
// after its object (a future, a bound actor call) has completed. A closure given to a parameter declared
// DMibRunsGivenFunctionBeforeCompletion of a call whose result has such a member called on it in the same full expression
// (directly, or through a member that gives a view of its object, DMibReturnsPart() in the object form) has run to completion
// when that expression ends: read like one awaited where it is made. Stays reported: the result stored and waited on in a later
// statement, a wait by other means, a member not declared so. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CFutureW
{
	CFutureW();
	DMibWaitsForCompletion void f_Wait();
	DMibWaitsForCompletion int f_Sync();
	void f_WaitUndeclared();
	void f_Event();
	DMibReturnsPart() CFutureW &f_Self() { return *this; }
};
template <typename tf_FFunction> CFutureW fg_CallW(DMibRunsGivenFunctionBeforeCompletion tf_FFunction &&_fFunction) { _fFunction(); return CFutureW(); }
CFutureW fg_OtherW();
void w1(int const &_p) { int Local = 0; fg_CallW([&] { (void)(Local + _p); }).f_Wait(); } // C: waited in the same full expression
void w2(int const &_p) { int Local = 0; (void)fg_CallW([&] { (void)(Local + _p); }).f_Sync(); } // C: a member that returns a value
void w3(int const &_p) { int Local = 0; fg_CallW([&] { (void)(Local + _p); }).f_Self().f_Wait(); } // C: through a member that gives a view of its object
void w4(int const &_p) { int Local = 0; auto Future = fg_CallW([&] { (void)(Local + _p); }); Future.f_Wait(); } // W: stored, waited in a later statement
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
void w5(int const &_p) { int Local = 0; fg_CallW([&] { (void)(Local + _p); }).f_Event(); } // W: a wait by other means
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
void w6(int const &_p) { int Local = 0; fg_CallW([&] { (void)(Local + _p); }).f_WaitUndeclared(); } // W: a member not declared
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
void w7(int const &_p) { int Local = 0; fg_CallW([&] { (void)(Local + _p); }); fg_OtherW().f_Wait(); } // W: the wait of ANOTHER future
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}

// The wait covers a COROUTINE closure's whole run (the caller blocks until the future the dispatch gives has completed, not
// only to its first suspension), and a closure given to a local generic closure that hands it to such a call and waits.
using namespace NMib::NConcurrency;
template <typename tf_FFunction> CFutureW fg_DispatchW(TCActor<> const &_Actor, DMibRunsGivenFunctionBeforeCompletion tf_FFunction &&_fFunction) { return CFutureW(); }
void w8(TCActor<> const &_Actor)
{
	int Values[4] = {};
	fg_DispatchW(_Actor, [&]() -> TCUnsafeFuture<int> { for (auto &Value : Values) Value = 1; co_return 1; }).f_Wait(); // C: a coroutine closure, waited in the same full expression
}
void w9(TCActor<> const &_Actor)
{
	int Values[4] = {};
	fg_DispatchW(_Actor, [&]() -> TCUnsafeFuture<int> { for (auto &Value : Values) Value = 1; co_return 1; }); // W: not waited
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'Values' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
unsigned w10(TCActor<> const &_Actor)
{
	auto fBoilerplate = [&](auto const &_fToDispatch) { fg_DispatchW(_Actor, _fToDispatch).f_Wait(); return 1u; };
	int Local = 0;
	return fBoilerplate([&]() { Local = 5; }); // C: handed to the dispatch and waited
}
unsigned w11(TCActor<> const &_Actor)
{
	auto fBoilerplate = [&](auto const &_fToDispatch) { fg_DispatchW(_Actor, _fToDispatch); return 1u; };
	int Local = 0;
	return fBoilerplate([&]() { Local = 5; }); // W: handed to the dispatch, not waited
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
}
