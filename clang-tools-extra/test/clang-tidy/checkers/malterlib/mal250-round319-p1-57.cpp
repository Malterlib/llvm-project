// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-57 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CA : CActor
{
	TCFuture<int> f_Stepped()
	{
		auto p = mp_Fixed.data();
		++p;
		auto const &r = *p;
		co_await fg_Suspend();
		co_return r; // C
	}
	TCFuture<int> f_SteppedKept()
	{
		auto p = mp_Fixed.data();
		p += 1;
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_Plus()
	{
		auto p = mp_Fixed.data();
		auto const &r = *(p + 1);
		co_await fg_Suspend();
		co_return r; // C control
	}
	TCFuture<int> f_SteppedLive()
	{
		auto p = mp_Live.data();
		++p;
		co_await fg_Suspend();
		co_return *p; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	std::vector<int> mp_Live;
};
