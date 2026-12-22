// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The real holders: the function object a closure is converted to has a converting constructor that DECLARES that it keeps the
// argument (DMibKeepsArgument), made as a temporary and given to a keeping parameter of a local object (a vector's `f_Insert`,
// a parameters object's constructor): the temporary is no variable, what keeps the closure is the local it is given to, and it
// ends no later than what the closure captures. The address of a closure given to a pointer to const parameter that isn't
// declared to keep it isn't kept either (the local's address, as for any local). W: reported, C: clean.
// (Given converted a closure is reported in any case until 7.2.1g, R248 (a).)
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CFnK
{
	template <typename tf_F> CFnK(DMibKeepsArgument tf_F &&_f) : mp_p((void *)&_f) {}
	CFnK(CFnK &&) = default;
	void *mp_p;
};
struct CVecK { void f_Insert(DMibKeepsArgument CFnK &&_f); CFnK *m_p; };
struct CParamsK { CParamsK(int _Name, DMibKeepsArgument CFnK const &_f); ~CParamsK(); };
int fg_Color(int, int);
inline CVecK g_Checks;
void fg_Chained(int _Flags)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
	CVecK Checks;
	Checks.f_Insert([&fColor] { fColor(1); }); // W known false until 7.2.1g: Checks ends before fColor
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: '_Flags' ends with its scope, but what is kept here refers t{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:20: warning: 'fColor' ends with its scope, but what is kept here refers t{{.*}}
}
void fg_Plain(int _Value)
{
	int Local = _Value;
	CVecK Checks;
	Checks.f_Insert([&] { (void)Local; }); // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Local' ends with its scope, but a view of it (its address, {{.*}}
}
void fg_Parameter(int _Name, CFnK const &_fImp)
{
	CParamsK Params(_Name, [&] { (void)_fImp; }); // C: a closure over a const reference parameter
}
void fg_Global(int _Value)
{
	int Local = _Value;
	g_Checks.f_Insert([&] { (void)Local; }); // W: a global keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'Local' ends with its scope, but what is kept here refers to it (given to a parameter{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
}
void fg_HolderFirst(int _Value)
{
	CVecK Checks;
	int Local = _Value;
	Checks.f_Insert([&] { (void)Local; }); // W: the holder is declared before what it holds, and ends after it (R86)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures{{.*}}
}
void fg_MakeActive(void const *_p);
void fg_Keeper(DMibKeepsArgument void const *_p);
void fg_Address()
{
	int V = 0;
	auto fTest = [&]() { ++V; };
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'V' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
	fTest();
	fg_MakeActive((void const *)__builtin_addressof(fTest)); // W: to a parameter that declares nothing a closure leaves, also by its address (R168 (a))
}
void fg_LookAt(DMibNotGivenBack void const *_p);
void fg_AddressLent()
{
	int V = 0;
	auto fTest = [&]() { ++V; };
	fTest();
	fg_LookAt((void const *)__builtin_addressof(fTest)); // C: declared not to give it back
}
void fg_AddressKept()
{
	int V = 0;
	auto fTest = [&]() { ++V; };
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'V' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
	fTest();
	fg_Keeper(&fTest); // W: declared to keep it
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fTest' ends with its scope, but what is kept here refers to it (given to a parameter{{.*}}
}

// A free function with a parameter declared DMibKeepsArgument whose by-value result can hold a view (a filter made of what it is
// given, p79): the RESULT keeps it, and a result that is a temporary the same full expression consumes (given to a parameter that
// runs it in place, or discarded) ends with the expression. Kept in a static, returned, or given to a parameter that runs it at a
// scope's end, the free function keeps it beyond the call as declared.
struct CFilterK { template <typename tf_F> CFilterK(tf_F &&_f) { mp_p = (void *)&_f; } void *mp_p; };
struct COptionsK { bool m_bRecursive = false; };
CFilterK fg_FilterK(DMibKeepsArgument COptionsK const *_pOptions, DMibKeepsArgument int const *_pCounter);
void fg_FindK(int _Path, DMibRunsGivenFunctionInPlace CFilterK const &_fFilter);
void fg_FilterInPlace(int _Path)
{
	int Counter = 0;
	COptionsK Options;
	fg_FindK(_Path, fg_FilterK(&Options, &Counter)); // C: consumed by the call that runs it in place
}
void fg_FilterDiscarded()
{
	int Counter = 0;
	COptionsK Options;
	fg_FilterK(&Options, &Counter); // C: discarded
}
void fg_FilterStatic()
{
	int Counter = 0;
	COptionsK Options;
	static CFilterK s_Kept = fg_FilterK(&Options, &Counter); // W: kept in a static
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'Options' ends with its scope, but what is kept here refers to it (given to a paramet{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'Counter' ends with its scope, but what is kept here refers to it (given to a paramet{{.*}}
	(void)s_Kept;
}
