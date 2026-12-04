// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.SafeCallees: 'fg_LocallyListed'}}" -- -I %S/Inputs

// Round 341, keeps-function findings 1 and 2: VLA sizes are evaluated code
// wherever the type appears (behind a pointer or __typeof__, in a
// declaration or as the type operand of sizeof, the operand of sizeof(expr)
// of a variably modified type); the verification of a keeper uses the
// SHARED SafeCallees list, not one check's local edits of it (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
template <typename F> int fg_Leak(F _f);
template <typename F> void fg_LocallyListed(F _f);
template <typename F> DMibKeepsGivenFunction void fg_Pointer(F _f)
{
	char (*pRows)[fg_Leak(_f)] = nullptr; // W (not reported by aecc98026695)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_Pointer' is not analysed by the malterlib checks because it uses a variably modified t{{.*}}
	(void)pRows;
}
template <typename F> DMibKeepsGivenFunction void fg_TypeOf(F _f)
{
	__typeof__(char[fg_Leak(_f)]) Buffer; // W (not reported by aecc98026695)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_TypeOf' is not analysed by the malterlib checks because it uses a variably modified ty{{.*}}
	(void)Buffer;
}
template <typename F> DMibKeepsGivenFunction unsigned long fg_SizeofTypeOf(F _f)
{
	return sizeof(__typeof__(char[fg_Leak(_f)])); // W (not reported by aecc98026695)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_SizeofTypeOf' is not analysed by the malterlib checks because it uses a variably modif{{.*}}
}
template <typename F> DMibKeepsGivenFunction unsigned long fg_SizeofExpression(F _f, int _n)
{
	char Buffer[_n];
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_SizeofExpression' is not analysed by the malterlib checks because it uses a variably m{{.*}}
	return sizeof((fg_Leak(_f), Buffer)); // W (not reported by aecc98026695; the new engine: not analysed, warned above)
}
template <typename F> DMibKeepsGivenFunction unsigned long fg_SizeofPlain(F _f)
{
	return sizeof((fg_Leak(_f), 1)); // C unevaluated
}
template <typename F> DMibKeepsGivenFunction void fg_HandedLocally(F _f)
{
	fg_LocallyListed(_f); // W (not reported by aecc98026695) only this check's own list names it
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'fg_HandedLocally' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}
}
struct CPlain { TCFuture<int> operator()() const; };
inline void fg_Instantiate()
{
	CPlain f;
	fg_Pointer(f);
	fg_TypeOf(f);
	(void)fg_SizeofTypeOf(f);
	(void)fg_SizeofExpression(f, 2);
	(void)fg_SizeofPlain(f);
	fg_HandedLocally(f);
}
