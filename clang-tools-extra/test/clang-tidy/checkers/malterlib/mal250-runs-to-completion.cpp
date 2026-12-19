// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibRunsGivenFunctionToCompletion on a callable parameter: the function calls what it is given and, when that is a
// coroutine or gives a future, waits for it to finish before it returns (the test framework's
// f_ProcessAsyncCategory, which runs the coroutine with a synchronous call). An ordinary closure given to it is in
// place; a COROUTINE closure doesn't leave (its frame is gone when the function has returned), which
// DMibRunsGivenFunctionInPlace doesn't say: given to a parameter declared only so, a coroutine closure still leaves;
// undeclared, any closure leaves. The callee side is trusted, not verified. KeptConstParameters only; W: reported
// with the option, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CS { int *m_p = nullptr; };
template <typename tf_FFunction>
void fg_RunToCompletion(DMibRunsGivenFunctionToCompletion tf_FFunction &&_fFunction) { (void)_fFunction().f_CallSync(); }
template <typename tf_FFunction>
void fg_RunUndeclared(tf_FFunction &&_fFunction) { (void)_fFunction().f_CallSync(); }
template <typename tf_FFunction>
void fg_RunInPlace(DMibRunsGivenFunctionInPlace tf_FFunction &&_fFunction) { (void)_fFunction().f_CallSync(); }
template <typename tf_FFunction>
void fg_RunBoth(DMibRunsGivenFunctionInPlace DMibRunsGivenFunctionToCompletion tf_FFunction &&_fFunction) { (void)_fFunction().f_CallSync(); }
template <typename tf_FFunction>
void fg_RunPlainToCompletion(DMibRunsGivenFunctionToCompletion tf_FFunction &&_fFunction) { _fFunction(); }
template <typename tf_FFunction>
void fg_RunPlainUndeclared(tf_FFunction &&_fFunction) { _fFunction(); }
void fg_Leave(DMibKeepsArgument NMib::NFunction::TCFunction<void ()> const &_fFunction);

// A coroutine closure capturing a local and a parameter by reference.
void q1(CS const &_p) { int Local = 0; fg_RunToCompletion([&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }); } // C declared to completion
void q2(CS const &_p) { int Local = 0; fg_RunUndeclared([&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }); } // W undeclared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:58: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
void q3(CS const &_p) { int Local = 0; fg_RunBoth([&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }); } // C in place and to completion
void q4(CS const &_p) { int Local = 0; fg_RunInPlace([&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }); } // W in place only: a coroutine's frame outlives an in-place call
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:55: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:55: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// An ordinary closure.
void q5(CS const &_p) { int Local = 0; fg_RunPlainToCompletion([&]() { Local += _p.m_p ? 1 : 0; }); } // C in place
void q6(CS const &_p) { int Local = 0; fg_RunPlainUndeclared([&]() { Local += _p.m_p ? 1 : 0; }); } // W undeclared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:63: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:63: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// The closure kept in a local and given to it stays in place only when it is only given so.
void q7(CS const &_p) { int Local = 0; auto fRun = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }; fg_RunToCompletion(fRun); fg_Leave(fRun); } // W also given to what keeps it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:53: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:53: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
