// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A NAMED local closure converted to a function object (a type-erased holder made at the argument) for a parameter declared
// DMibRunsGivenFunctionInPlace is in place as the closure written at the call is: the temporary holder lives only for the call,
// whether its converting constructor declares that it keeps the argument or says nothing. Given to a parameter that doesn't run
// it in place, or kept in a holder that is a variable, it still leaves. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
template <typename t_CSignature> struct TCFunctionNoAlloc;
template <typename t_CResult, typename... tp_CArguments>
struct TCFunctionNoAlloc<t_CResult (tp_CArguments...)>
{
	template <typename tf_CFunction>
	TCFunctionNoAlloc(tf_CFunction &&_Function) { mp_pData = (void *)&_Function; }
	void *mp_pData;
	void operator () (tp_CArguments...) const;
};
void fg_Enum(DMibRunsGivenFunctionInPlace TCFunctionNoAlloc<void (int _Value)> const &_fFunctor);
void fg_Keep(TCFunctionNoAlloc<void (int _Value)> const &_fFunctor);
inline TCFunctionNoAlloc<void (int)> *g_pHeld;
void fg_Named()
{
	int Sum = 0;
	auto fAdd = [&](int _Value) { Sum += _Value; };
	fg_Enum(fAdd); // C: converted to a temporary function object bound to the in-place parameter
	fg_Enum([&](int _Value) { Sum += _Value; }); // C: written there
}
void fg_NamedKept()
{
	int Sum = 0;
	auto fAdd = [&](int _Value) { Sum += _Value; };
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Sum' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
	fg_Enum(fAdd);
	fg_Keep(fAdd); // W: a parameter that doesn't run it in place
}
void fg_NamedHolder()
{
	int Sum = 0;
	auto fAdd = [&](int _Value) { Sum += _Value; };
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Sum' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
	TCFunctionNoAlloc<void (int)> Holder(fAdd);
	g_pHeld = &Holder; // W: kept in a holder that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'Holder' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
