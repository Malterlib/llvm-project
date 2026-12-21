// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs

// `[this]` of a coroutine lambda is a capture like any other, also in an actor: read after the closure ended it is reported,
// since the pointer is read from the closure (R56, B13).
#include "malterlib-concurrency.h"
using FI = TCFuture<int>;
FI S();
struct CApp : CActor
{
	int m_n = 0;
	FI f_1() { return [this]() -> FI { co_await S(); co_return m_n; }(); } // W [12.5.4]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
};
struct CPlain
{
	int m_n = 0;
};
