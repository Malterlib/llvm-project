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
