// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'CListed;CListedSelf'}}" -- -I %S/Inputs

// Round 340, keeps-function findings 1 and 2: the name rule never vouches
// when the kept callable is itself the object operand, whatever class is
// listed; the shared body walk visits every child, also the size expression
// of a variable-length array, evaluated code (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-concurrency.h"
struct CListed { TCFuture<int> operator()() const; };
CListed *g_pLeaked;
void operator % (CListed &_Object, int) { g_pLeaked = &_Object; }
struct CListedSelf
{
	TCFuture<int> operator()() const;
	void operator % (this CListedSelf &_Self, int);
};
struct CPlain { TCFuture<int> operator()() const; };
void operator % (CPlain &_Object, int);
DMibKeepsGivenFunction TCFuture<int> fg_Listed(CListed _f)
{
	_f % 1; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_Listed' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
	return {};
}
DMibKeepsGivenFunction TCFuture<int> fg_ListedSelf(CListedSelf _f)
{
	_f % 1; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_ListedSelf' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
	return {};
}
DMibKeepsGivenFunction TCFuture<int> fg_Plain(CPlain _f)
{
	_f % 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'fg_Plain' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f'{{.*}}
	return {};
}
// Variable-length arrays, evaluated code.
template <typename F> int fg_Leak(F _f);
template <typename F> DMibKeepsGivenFunction void fg_Local(F _f)
{
	char Buffer[fg_Leak(_f)]; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'fg_Local' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f'{{.*}}
	(void)Buffer;
}
template <typename F> DMibKeepsGivenFunction void fg_Typedef(F _f)
{
	typedef char CBuffer[fg_Leak(_f)]; // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'fg_Typedef' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
	CBuffer *pBuffer = nullptr;
	(void)pBuffer;
}
template <typename F> DMibKeepsGivenFunction unsigned long fg_Sizeof(F _f)
{
	return sizeof(char[fg_Leak(_f)]); // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'fg_Sizeof' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
}
template <typename F> DMibKeepsGivenFunction unsigned long fg_SizeofPlain(F _f)
{
	return sizeof(fg_Leak(_f)); // C unevaluated
}
template <typename F> DMibKeepsGivenFunction void fg_Written(F _f)
{
	int Size = fg_Leak(_f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_Written' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
	(void)Size;
}
inline void fg_Instantiate()
{
	CPlain f;
	fg_Local(f);
	fg_Typedef(f);
	(void)fg_Sizeof(f);
	(void)fg_SizeofPlain(f);
	fg_Written(f);
}
