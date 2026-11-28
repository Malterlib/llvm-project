// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.SafeCallees: '-fg_CallSafe'}}" -- -I %S/Inputs

// Round 324, keeps-function finding 1: an annotated fg_CallSafe, as in
// Malterlib, is still judged by its name, so unlisted it vouches for nothing
// (lines marked // W must warn).
#include "malterlib-concurrency.h"
namespace NReal
{
	template <typename t_FCallable>
	DMibKeepsGivenFunction TCFuture<int> fg_CallSafe(t_FCallable &&_fCallable)
	{
		return {};
	}
}
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_Keep(F _f)
{
	return NReal::fg_CallSafe(_f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'fg_Keep' is declared to keep the callable it is given (DMibKe{{.*}}
}
inline TCFuture<int> g_Kept = fg_Keep([]() -> TCFuture<int> { co_return 0; });
