// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-45 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CA : CActor
{
	TCFuture<int> f_Static()
	{
		static auto p = &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_StaticAnnotated()
	{
		static auto p = &mp_Annotated[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Local()
	{
		auto p = &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C control
	}
	TCFuture<int> f_StaticLive()
	{
		static auto p = &mp_Live[0];
		co_await fg_Suspend();
		co_return *p; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	DMibSetInConstructor TCVector<int> mp_Annotated;
	std::vector<int> mp_Live;
};
