// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, keeps-function finding 2: a copy or move constructor is looked
// through as a copy only when nothing beyond the copied object is passed,
// every other argument a defaulted one (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-concurrency.h"
struct CRef
{
	CRef(CRef const &_Other, int _Mode = 0) : m_pOther(_Mode ? &_Other : nullptr) {}
	TCFuture<int> operator()() const;
	CRef const *m_pOther = nullptr;
};
struct CRefSeparate
{
	CRefSeparate(CRefSeparate const &) = default;
	CRefSeparate(CRefSeparate const &_Other, int _Mode) : m_pOther(_Mode ? &_Other : nullptr) {}
	TCFuture<int> operator()() const;
	CRefSeparate const *m_pOther = nullptr;
};
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
DMibKeepsGivenFunction TCFuture<int> fg_Written(CRef _f)
{
	return fg_Keeps(CRef(_f, 1)); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_Written' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_Defaulted(CRef _f)
{
	return fg_Keeps(_f); // C the copy into the parameter, its other argument defaulted
}
DMibKeepsGivenFunction TCFuture<int> fg_Separate(CRefSeparate _f)
{
	return fg_Keeps(CRefSeparate(_f, 1)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'fg_Separate' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
}
