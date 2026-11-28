// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'CListedScope'}}" -- -I %S/Inputs

// Round 332, keeps-function finding 1: the class form covers every operator
// whose object operand is of a class declared so, member or non-member, as
// the name rule covers them for a listed class, in the verification (C1(d))
// and the credit alike (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"

using NMib::fg_Move;
TCFuture<int> fg_Suspend();
struct CListedScope
{
	template <typename F> friend TCFuture<int> operator % (CListedScope &&_Scope, F &&_f) { return {}; }
};
struct DMibKeepsGivenFunction CDeclaredScope
{
	template <typename F> friend TCFuture<int> operator % (CDeclaredScope &&_Scope, F &&_f) { return {}; }
};
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Listed(F _f)
{
	co_return co_await (CListedScope() % fg_Move(_f)); // C
}
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Declared(F _f)
{
	co_return co_await (CDeclaredScope() % fg_Move(_f)); // C (reported by e07b8e655b6f)
}
struct CRun { TCFuture<int> operator () () const; };
inline TCFuture<int> g_Listed = fg_Listed(CRun());
inline TCFuture<int> g_Declared = fg_Declared(CRun());
void fg_Credit(int _n)
{
	auto fClosure = [_n]() -> TCFuture<int> { co_await fg_Suspend(); co_return _n; };
	(void)(CListedScope() % fClosure); // C
	(void)(CDeclaredScope() % fClosure); // C (reported by e07b8e655b6f)
}
