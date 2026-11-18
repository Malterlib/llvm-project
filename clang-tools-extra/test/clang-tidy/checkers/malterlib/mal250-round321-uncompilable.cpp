// Round 321, V79: the verification of DMibKeepsGivenFunction, its override
// rule, and the other annotations of MAL-250, stay silent in a translation
// unit that doesn't compile, like the rest of the checks: the errors are
// reported, nothing else. The same code without the error is reported (the
// second run).
// RUN: not clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-lambda-call,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++20 -I %S/Inputs -DBROKEN 2>&1 | FileCheck --implicit-check-not='[malterlib-' --check-prefix=CHECK-BROKEN %s
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-lambda-call,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++20 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-FINE %s

#include "malterlib-concurrency.h"

#ifdef BROKEN
CMissingType g_Broken;
// CHECK-BROKEN: error: unknown type name 'CMissingType'
#endif

// A body that lets the callable go.
template <typename tf_FFunction>
DMibKeepsGivenFunction TCFuture<int> fg_Keep(tf_FFunction _fFunction)
{
	return _fFunction();
}
// CHECK-FINE-DAG: :[[@LINE-2]]:9: warning: 'fg_Keep' is declared to keep the callable it is given
TCFuture<int> fg_Use(int _Value)
{
	return fg_Keep([_Value]() -> TCFuture<int> { co_return _Value; });
}

// An override declared otherwise.
struct CBase
{
	DMibKeepsGivenFunction virtual void f_Run(TCFunction<void ()> _fFunction);
};
struct CDerived : CBase
{
	void f_Run(TCFunction<void ()> _fFunction) override;
// CHECK-FINE-DAG: :[[@LINE-1]]:7: warning: 'f_Run' isn't declared to keep the callable it is given
};

// DMibStaticStorage where it is a misuse.
DMibStaticStorage int g_Misused;
// CHECK-FINE-DAG: :[[@LINE-1]]:23: warning: 'g_Misused' is declared to point to what has static storage
