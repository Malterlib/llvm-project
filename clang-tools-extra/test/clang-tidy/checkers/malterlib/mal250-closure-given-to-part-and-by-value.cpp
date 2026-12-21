// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure given as an argument doesn't leave by that giving when the parameter runs it in place or to completion, by
// reference or BY VALUE (the copy lives only for the call), or when the result refers to it (DMibReturnsPart,
// DMibForwardsArgument: the result may hold a view of it, which is the local-lifetime rule's ordinary question of the result,
// not a leaving by itself). A local closure that is captured by reference and only called inside such a closure is in place
// like any other. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
template <typename t_CType>
struct TCExpression
{
	t_CType m_Lambda;
	bool operator == (bool _bRight) const { return m_Lambda() == _bRight; }
};
template <typename tf_CType>
DMibUnverified TCExpression<tf_CType> fg_GetExpression(DMibReturnsPart() tf_CType _Type) { return {_Type}; }
bool fg_Test(bool _bValue);
inline bool g_bKept;
void fg_ExpectException(int _Value)
{
	int Local = _Value;
	auto fCallWithError = [&] { return Local > 1; };
	fg_Test(fg_GetExpression([&]() { return fCallWithError(); }) == true); // C: the closure of the macro is given to a parameter whose result refers to it, the full expression ends before Local
}
void fg_ExpectNamed(int _Value)
{
	int Local = _Value;
	auto fCallWithError = [&] { return Local > 1; };
	auto fExpression = [&]() { return fCallWithError(); };
	fg_Test(fg_GetExpression(fExpression) == true); // C: by name too
}
template <typename tf_CType>
static void fsg_CallFunctor(DMibRunsGivenFunctionInPlace tf_CType _Functor) { _Functor(); }
int fg_ByValueInLoop()
{
	int Result = 0;
	int Number = 5;
	auto fLambda = [&]() { Result += Number; };
	for (int iRun = 0; iRun < 100; ++iRun)
		fsg_CallFunctor(fLambda); // C: a copy taken by value by a parameter that runs it in place
	return Result;
}
template <typename tf_CType>
static void fsg_Keep(tf_CType _Functor) { (void)sizeof(_Functor); }
int fg_ByValueKept()
{
	int Result = 0;
	auto fLambda = [&]() { Result += 1; }; // W: given by value to a parameter that doesn't run it in place
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	fsg_Keep(fLambda);
	return Result;
}
void fg_ReturnedLeaves(int _Value)
{
	int Local = _Value;
	auto fCallWithError = [&] { return Local > 1; };
	static bool bHeld = false;
	(void)bHeld;
	auto fOuter = [&]() { return fCallWithError(); };
	g_bKept = fOuter(); // C: only called
}
