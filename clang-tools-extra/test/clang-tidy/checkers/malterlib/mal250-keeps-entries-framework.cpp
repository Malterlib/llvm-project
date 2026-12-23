// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The framework's functions declared DMibKeepsEntries on a parameter, as they are written (keeps-entries-declared.md), and wrong twins
// of them. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-runs-to-completion.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#define KEEPS DMibKeepsEntries
struct CE { int m_V; int *m_p; }; using LL = TCLinkedList<CE>; using CM = TCMap<int, CE>; inline CE g_E; inline CE *g_pE; bool fg_B();
namespace NOwn {
struct CIteratorEndSentinel { };
template <typename C> constexpr auto begin(KEEPS C &&_Container) -> decltype(_Container.f_GetIterator()) { return _Container.f_GetIterator(); } // C
template <typename C> constexpr CIteratorEndSentinel end(KEEPS C &&_Container) { return {}; } // C
template <typename T> constexpr T *begin(DMibReturnsPart() KEEPS TCVector<T> &_Container) { return &_Container[0]; } // C
template <typename C> constexpr auto fg_Bad1(KEEPS C &&_Container) -> decltype(_Container.f_GetIterator()) { _Container.f_Clear(); return _Container.f_GetIterator(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_Container' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule {{.*}}
}
void u01(LL &_l, CM &_m, TCVector<CE> &_v) { NOwn::begin(_l); NOwn::end(_l); NOwn::begin(_m); NOwn::begin(_v); NOwn::fg_Bad1(_l); }
template <typename tf_CContainer, typename tf_FFunctor>
DMibRunsToCompletion TCFuture<int> fg_Parallel(KEEPS tf_CContainer &&_Container, DMibRunsGivenFunctionBeforeCompletion tf_FFunctor &&_fFunctor, bool _bSingle)
{
	if (_bSingle)
	{
		TCFutureVector<int> Results;
		for (auto &Value : _Container)
			_fFunctor(Value) > Results; // C
		co_await fg_AllDone(Results);
		co_return 0;
	}
	TCFutureVector<int> Results;
	for (auto &Value : _Container) // W right, but that it is joined can't be told: awaited later, by no guard. The real one is DMibUnverified for it
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_Container' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or move{{.*}}
		g_Dispatch / [&, pValue = &Value]() -> TCFuture<int> { return _fFunctor(*pValue); } > Results;
	for (auto &Value : _Container)
		_fFunctor(Value) > Results; // C
	co_await fg_AllDone(Results);
	co_return 0;
}
template <typename tf_CContainer, typename tf_FFunctor>
DMibRunsToCompletion TCFuture<int> fg_ParallelBad(KEEPS tf_CContainer &&_Container, DMibRunsGivenFunctionBeforeCompletion tf_FFunctor &&_fFunctor)
{
	TCFutureVector<int> Results;
	for (auto &Value : _Container) // W its closure keeps the address of each
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_Container' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or move{{.*}}
		g_Dispatch / [&, pValue = &Value]() -> TCFuture<int> { g_pE = pValue; return _fFunctor(*pValue); } > Results;
	co_await fg_AllDone(Results);
	co_return 0;
}
template <typename tf_CContainer, typename tf_FFunctor>
DMibRunsToCompletion TCFuture<int> fg_Each(KEEPS tf_CContainer &&_Container, DMibRunsGivenFunctionBeforeCompletion tf_FFunctor &&_fFunctor)
{
	for (auto &Value : _Container)
		co_await (g_Dispatch / [&, pValue = &Value]() -> TCFuture<int> { return _fFunctor(*pValue); }); // C joined where it is dispatched
	co_return 0;
}
template <typename tf_CContainer, typename tf_FFunctor>
TCFuture<int> fg_EachBad(KEEPS tf_CContainer &&_Container, DMibRunsGivenFunctionBeforeCompletion tf_FFunctor &&_fFunctor)
{
	for (auto &Value : _Container) // W this one can be ended while it runs
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_Container' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or move{{.*}}
		co_await (g_Dispatch / [&, pValue = &Value]() -> TCFuture<int> { return _fFunctor(*pValue); });
	co_return 0;
}
TCFuture<int> u03(CM &_m) { co_await fg_Each(_m, [](CE &) -> TCFuture<int> { co_return 0; }); co_await fg_EachBad(_m, [](CE &) -> TCFuture<int> { co_return 0; }); co_return 0; }
TCFuture<int> u02(CM &_m) { co_await fg_Parallel(_m, [](CE &) -> TCFuture<int> { co_return 0; }, fg_B()); co_await fg_ParallelBad(_m, [](CE &) -> TCFuture<int> { co_return 0; }); co_return 0; }
