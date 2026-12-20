// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The callable of a parameter declared DMibRunsGivenFunctionInPlace converted to a TEMPORARY type-erased function object made
// at the argument and bound to a parameter that runs it in place (or to completion): the temporary lives only for the
// call. What the type-erased class declares for that to be read: its converting constructor keeps the callable
// (DMibKeepsArgument on the parameter, as for any holder); a class that declares nothing is a holder the check doesn't
// know. A parameter declared to run it to completion is at least in place. W: reported, C: clean.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CFunction
{
	template <typename tf_FFunction>
	CFunction(DMibKeepsArgument tf_FFunction &&_fFunction) : mp_pFunction((void *)&_fFunction) {}
	void operator () () const;
	void *mp_pFunction;
};
struct CUndeclared
{
	template <typename tf_FFunction>
	CUndeclared(tf_FFunction &&_fFunction) : mp_pFunction((void *)&_fFunction) {}
	void operator () () const;
	void *mp_pFunction;
};
void fg_ProcessInPlace(DMibRunsGivenFunctionInPlace CFunction &&_fFunction);
void fg_ProcessConst(DMibRunsGivenFunctionInPlace CFunction const &_fFunction);
void fg_ProcessToCompletion(DMibRunsGivenFunctionToCompletion CFunction &&_fFunction);
void fg_ProcessUndeclared(DMibRunsGivenFunctionInPlace CUndeclared &&_fFunction);
void fg_ProcessKept(CFunction &&_fFunction);
template <typename tf_FCategory>
void fg_Category(DMibRunsGivenFunctionInPlace tf_FCategory &&_fCategory)
{
	fg_ProcessInPlace(_fCategory); // C: a temporary CFunction made from it, ended with the full expression
	fg_ProcessConst([&] { _fCategory(); }); // C: a closure capturing it, converted to a temporary
	fg_ProcessToCompletion(_fCategory); // C: it runs it to completion before it returns
}
template <typename tf_FCategory>
void fg_CategoryUndeclared(DMibRunsGivenFunctionInPlace tf_FCategory &&_fCategory)
{
	fg_ProcessUndeclared(_fCategory); // W: the class doesn't say that it keeps the callable
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_CategoryUndeclared' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fCategory' can be kept here or called after it returns{{.*}}
}
template <typename tf_FCategory>
void fg_CategoryKept(DMibRunsGivenFunctionInPlace tf_FCategory &&_fCategory)
{
	fg_ProcessKept(_fCategory); // W: the temporary is bound to a parameter that may keep it
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_CategoryKept' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fCategory' can be kept here or called after it returns{{.*}}
}
void fg_Use(int &o_Value)
{
	fg_Category([&] { ++o_Value; });
	fg_CategoryUndeclared([&] { ++o_Value; });
	fg_CategoryKept([&] { ++o_Value; });
}
