// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call,malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 323, keeps-function findings 1 and 3 (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Suspend();
void detach(TCFuture<int>);
using FCallback = NMib::NFunction::TCFunction<TCFuture<int> ()>;

// 1: a class's annotation doesn't cover a constructor explicitly specialized
// for one instantiation that isn't declared so itself.
template <class T> struct DMibKeepsGivenFunction TCBox
{
	TCBox(FCallback _f);
};
template <> inline TCBox<char>::TCBox(FCallback _f) { detach(_f()); } // C not declared so itself: not verified
void fg_Box(int _n)
{
	FCallback fClosure = [_n]() -> TCFuture<int> { co_await fg_Suspend(); co_return _n; };
	TCBox<char> Box(fClosure); // W not credited
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	TCBox<int> Kept(fClosure); // C
}

// 3: a listed name annotated DMibKeepsGivenFunction, as in Malterlib, is
// still judged by its name: fg_CallSafe calls what it is given right away.
namespace NReal
{
	template <typename t_FCallable>
	DMibKeepsGivenFunction TCFuture<int> fg_CallSafe(t_FCallable &&_fCallable)
	{
		return {};
	}
}
TCFuture<int> fg_CallSafeAnnotated()
{
	int Value = 1;
	co_return co_await NReal::fg_CallSafe([&Value]() -> TCFuture<int> { int Copy = Value; co_await fg_Suspend(); co_return Copy; }); // C
}
