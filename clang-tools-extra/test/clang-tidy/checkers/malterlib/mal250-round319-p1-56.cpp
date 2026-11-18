// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-56 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CRecord { int m_N = 0; };
struct CA : CActor
{
	TCFuture<int> f_Braced()
	{
		auto const &r{mp_Fixed[0]};
		co_await fg_Suspend();
		co_return r.m_N; // C
	}
	TCFuture<int> f_Equals()
	{
		auto const &r = mp_Fixed[0];
		co_await fg_Suspend();
		co_return r.m_N; // C control
	}
	TCFuture<int> f_BracedInt()
	{
		auto const &r{mp_Ints[0]};
		co_await fg_Suspend();
		co_return r; // C control2
	}
	TCVector<CRecord> const mp_Fixed;
	TCVector<int> const mp_Ints;
};
