// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, keeps-function findings 1 and 2: the verification uses the credit
// side's test of what the class form covers; an explicitly specialized member
// is covered only by its own annotation and is then verified (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CStore
{
	template <typename F> void f_Set(F _f);
};
template <typename T> struct DMibKeepsGivenFunction TCKeeper
{
	template <typename F> TCKeeper(F _f);
	template <typename F> TCKeeper &operator = (F _f);
};
// 1: an explicitly specialized constructor declared so itself is verified.
template <>
template <>
DMibKeepsGivenFunction TCKeeper<int>::TCKeeper(NMib::NFunction::TCFunction<TCFuture<int> ()> _f)
{
	CStore Store;
	Store.f_Set(fg_Move(_f)); // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: {{.*}} is declared to keep the callable it is given{{.*}}
}
// 2: an explicitly specialized operator = isn't covered by the class form.
template <>
template <>
TCKeeper<int> &TCKeeper<int>::operator = (NMib::NFunction::TCFunction<TCFuture<int> ()> _f);
DMibKeepsGivenFunction TCFuture<int> fg_Assign(NMib::NFunction::TCFunction<TCFuture<int> ()> _f)
{
	TCKeeper<int> Keeper(0);
	Keeper = fg_Move(_f); // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'fg_Assign' is declared to keep the callable it is given{{.*}}
	co_return 0;
}
