// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-58 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CA : CActor
{
	TCFuture<int> f_Elvis()
	{
		auto p = mp_Fixed.data() ?: &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_Cond(bool _b)
	{
		auto p = _b ? mp_Fixed.data() : &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C control
	}
	TCFuture<int> f_ElvisLive()
	{
		auto p = mp_Fixed.data() ?: mp_Live.data();
		co_await fg_Suspend();
		co_return *p; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	std::vector<int> mp_Live;
};
