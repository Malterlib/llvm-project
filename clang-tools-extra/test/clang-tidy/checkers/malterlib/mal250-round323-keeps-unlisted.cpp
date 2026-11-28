// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.SafeCallees: '-fg_CallSafe'}}" -- -I %S/Inputs

// Round 323, keeps-function finding 2: handing the parameter to fg_CallSafe
// vouches only when fg_CallSafe is credited under the options (lines marked
// // W must warn).
#include "malterlib-concurrency.h"
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_Keep(F _f)
{
	return fg_CallSafe(_f); // W fg_CallSafe isn't listed here
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_Keep' is declared to keep the callable it is given (DMibKe{{.*}}
}
inline TCFuture<int> g_Kept = fg_Keep([]() -> TCFuture<int> { co_return 0; });
