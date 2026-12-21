// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// `[this]` of a coroutine lambda is a capture like any other, also in an actor: read after the closure ended it is reported,
// since the pointer is read from the closure (R56, B13).
#include "malterlib-concurrency.h"
using FI = TCFuture<int>;
FI S();
struct CApp : CActor
{
	int m_n = 0;
	FI f_2() { return [pThis = this]() -> FI { co_await S(); co_return pThis->m_n; }(); } // W [12.5.4] the same, named
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a lambda coroutine that uses its captures after a suspension is called directly; the captures dangle when the closure is a temporary, so run{{.*}}
	FI f_11() { return [this]() -> FI { int n = m_n; co_await S(); co_return n; }(); } // C [12.5.4] read before the suspension
	FI f_12() { co_return co_await [this]() -> FI { co_await S(); co_return m_n; }(); } // C [12.5.4] awaited where it is called
};
struct CPlain
{
	int m_n = 0;
	FI f_1() { return [this]() -> FI { co_await S(); co_return m_n; }(); } // W [12.5.4] no actor
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a lambda coroutine that uses its captures after a suspension is called directly; the captures dangle when the closure is a temporary, so run{{.*}}
};
