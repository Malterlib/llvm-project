// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibRunsGivenFunctionInPlace verified by the ONE in-place notion of malterlib-actor-phase (calledOnlyInPlace): the
// callable captured, by reference or by copy, by a LOCAL closure that is only called is in place; so is a callable tested
// before it is called (a const conversion or a const member function giving a number keeps nothing); a function of
// InPlaceCallees given it (`std::apply`, `std::invoke`, `std::for_each`) runs it in place. A closure that leaves (kept, given
// away, returned) keeps it. W: reported, C: clean.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using NMib::fg_Forward;
namespace std
{
	template <typename tf_FFunctor, typename tf_CTuple> int apply(tf_FFunctor &&_fFunctor, tf_CTuple &&_Tuple) { return _fFunctor(_Tuple); }
	template <typename tf_FFunctor, typename... tfp_CArguments> int invoke(tf_FFunctor &&_fFunctor, tfp_CArguments &&... _Arguments) { return _fFunctor(_Arguments...); }
	template <typename tf_CIterator, typename tf_FFunctor> tf_CIterator for_each(tf_CIterator _First, tf_CIterator _Last, tf_FFunctor &&_fFunctor) { _fFunctor(0); return _First; }
}
namespace NInPlaceCallees
{
	template <typename tf_FFunctor> int fg_Run(tf_FFunctor &&_fFunctor) { return _fFunctor(); }
	template <typename tf_CFirst, typename tf_FFunctor> void fg_RunLast(tf_CFirst &&_First, tf_FFunctor &&_fFunctor) { (void)_First; (void)sizeof(_fFunctor); }
}
template <typename tf_FOnValue>
void fg_Local(int _X, DMibRunsGivenFunctionInPlace tf_FOnValue &&_fOnValue)
{
	auto fReport = [&](int _Value) { _fOnValue(_Value); };
	if (_X)
		fReport(_X); // C: the local closure is only called
	fReport(0);
}
template <typename tf_FOnValue>
void fg_Copy(int _X, DMibRunsGivenFunctionInPlace tf_FOnValue const &_fOnValue)
{
	auto fMeasure = [_fOnValue, _X]() { _fOnValue(_X); };
	fMeasure(); // C: the copy lives in a local closure that is only called
	fMeasure();
}
struct CFunction
{
	explicit operator bool () const;
	bool f_IsEmpty() const;
	void operator () (int _Value) const;
};
void fg_Tested(int _X, DMibRunsGivenFunctionInPlace CFunction const &_fOnChange)
{
	if (_fOnChange) // C
		_fOnChange(_X);
	if (!_fOnChange.f_IsEmpty()) // C
		_fOnChange(_X);
}
template <typename tf_FFunctor, typename tf_CTuple>
int fg_Apply(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor, tf_CTuple &&_Tuple)
{
	return std::apply(fg_Forward<tf_FFunctor>(_fFunctor), _Tuple); // C: the standard library's, a listed one
}
template <typename tf_FFunctor>
int fg_Invoke(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor) { return std::invoke(_fFunctor, 1); } // C
template <typename tf_FFunctor>
void fg_ForEach(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor, int *_pA, int *_pB) { std::for_each(_pA, _pB, _fFunctor); } // C: the third parameter
template <typename tf_FFunctor>
int fg_Own(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor) { return NInPlaceCallees::fg_Run(_fFunctor); } // C: the lit's own list
template <typename tf_FFunctor>
void fg_OwnLast(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor, int *_pA) { NInPlaceCallees::fg_RunLast(_pA, _fFunctor); } // C: the second parameter
template <typename tf_FFunctor>
void fg_OwnFirst(DMibRunsGivenFunctionInPlace tf_FFunctor &&_fFunctor, int *_pA) { NInPlaceCallees::fg_RunLast(_fFunctor, _pA); } // W: the first parameter of fg_RunLast isn't one
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'fg_OwnFirst' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fFunctor' can be kept here or called after it returns{{.*}}
inline void *g_pKept;
template <typename tf_FOnValue>
void fg_LocalKept(int _X, DMibRunsGivenFunctionInPlace tf_FOnValue &&_fOnValue)
{
	auto fReport = [&](int _Value) { _fOnValue(_Value); };
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'fg_LocalKept' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fOnValue' can be kept here or called after it returns{{.*}}
	g_pKept = &fReport; // W: the closure is kept
	fReport(_X);
}
template <typename tf_FOnValue>
void fg_CopyKept(int _X, DMibRunsGivenFunctionInPlace tf_FOnValue const &_fOnValue)
{
	auto fMeasure = [_fOnValue, _X]() { _fOnValue(_X); };
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'fg_CopyKept' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fOnValue' can be kept here or called after it returns{{.*}}
	g_pKept = &fMeasure; // W
	fMeasure();
}
int fg_Use(int &o_Sum)
{
	int a[2] = {};
	fg_Local(1, [&](int _Value) { o_Sum += _Value; });
	fg_Copy(1, [&](int _Value) { o_Sum += _Value; });
	fg_Tested(1, CFunction{});
	fg_Invoke([&](int _Value) { return _Value; });
	fg_ForEach([&](int _Value) { o_Sum += _Value; }, a, a + 2);
	fg_Own([&]() { return 1; });
	fg_OwnLast([&](int _Value) { o_Sum += _Value; }, a);
	fg_OwnFirst([&](int _Value) { o_Sum += _Value; }, a);
	fg_LocalKept(1, [&](int _Value) { o_Sum += _Value; });
	fg_CopyKept(1, [&](int _Value) { o_Sum += _Value; });
	return fg_Apply([&](int _Value) { return o_Sum + _Value; }, 0);
}
