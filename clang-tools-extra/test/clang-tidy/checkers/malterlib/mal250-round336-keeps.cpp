// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, keeps-function finding 1: besides a copy or move constructor,
// the only constructor looked through as a copy is one of a class declared
// DMibKeepsGivenFunction with exactly one parameter, of its own class, given
// exactly that one argument (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CRef
{
	CRef(CRef const &) = default;
	CRef(CRef const &_Other, int) : m_pOther(&_Other) {}
	TCFuture<int> operator () () const;
	CRef const *m_pOther = nullptr;
};
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
DMibKeepsGivenFunction TCFuture<int> fg_K1(CRef _f)
{
	return fg_Keeps(CRef(_f, 0)); // W (not reported by 2548c50cbdb0) refers to _f, which dies when fg_K1 returns
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_K1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_K2(CRef _f)
{
	return fg_Keeps(CRef(_f)); // W as at 2548c50cbdb0
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'fg_K2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
}
struct CRef2
{
	CRef2(CRef2 const &) = default;
	CRef2(int, CRef2 const &_Other) : m_pOther(&_Other) {}
	TCFuture<int> operator () () const;
	CRef2 const *m_pOther = nullptr;
};
DMibKeepsGivenFunction TCFuture<int> fg_K3(CRef2 _f)
{
	return fg_Keeps(CRef2(0, _f)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'fg_K3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
}
struct CBound
{
	CBound(CBound const &) = default;
	template <typename ...P> CBound(CBound const &_Other, P &&..._Params) : m_pOther(&_Other) {}
	TCFuture<int> operator () () const;
	CBound const *m_pOther = nullptr;
};
DMibKeepsGivenFunction TCFuture<int> fg_K4(CBound _f)
{
	return fg_Keeps(CBound(_f, 1)); // W (not reported by 2548c50cbdb0) the variadic form
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_K4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
}
