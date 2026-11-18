// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-55 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CEntry { int m_a[3]; };
struct CA : CActor
{
	TCFuture<int> f_Subscript()
	{
		auto const &r = mp_Fixed.data()[0];
		co_await fg_Suspend();
		co_return r; // C
	}
	TCFuture<int> f_AddressSubscript()
	{
		auto p = &mp_Fixed.data()[1];
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_ArrayStep()
	{
		auto const &r = (mp_Entries[0].m_a + 1)[0];
		co_await fg_Suspend();
		co_return r; // C
	}
	TCFuture<int> f_Deref()
	{
		auto const &r = *(mp_Fixed.data() + 0);
		co_await fg_Suspend();
		co_return r; // C control
	}
	TCFuture<int> f_LiveSubscript()
	{
		auto const &r = mp_Live.data()[0];
		co_await fg_Suspend();
		co_return r; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a su{{.*}}
	}
	TCVector<int> const mp_Fixed;
	TCVector<CEntry> const mp_Entries;
	std::vector<int> mp_Live;
};
