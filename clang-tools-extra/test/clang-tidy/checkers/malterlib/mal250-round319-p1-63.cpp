// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-63 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CA : CActor
{
	TCFuture<int const *> fp_FindFixed()
	{
		co_return &mp_Fixed[0];
	}
	TCFuture<int const *> fp_FindLive()
	{
		co_return &mp_Live[0];
	}
	TCFuture<int> f_MemberMove()
	{
		auto Pending = fp_FindFixed();
		auto p = co_await Pending.f_Move();
		co_await fg_Suspend();
		co_return *p; // W (VERIFY-GRAMMAR E: neither f_Move nor the co_return followed)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_FgMove()
	{
		auto Pending = fp_FindFixed();
		auto p = co_await fg_Move(Pending);
		co_await fg_Suspend();
		co_return *p; // W (VERIFY-GRAMMAR E: the co_return isn't followed)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_MemberMoveLive()
	{
		auto Pending = fp_FindLive();
		auto p = co_await Pending.f_Move();
		co_await fg_Suspend();
		co_return *p; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	std::vector<int> mp_Live;
};
