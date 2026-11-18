// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-62 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CEntry { int m_aItems[3]; };
struct CA : CActor
{
	TCFuture<int> f_Loop()
	{
		int Sum = 0;
		for (int const &x : mp_Fixed[0].m_aItems) // C
		{
			co_await fg_Suspend();
			Sum += x; // C
		}
		co_return Sum;
	}
	TCFuture<int> f_LoopMember()
	{
		int Sum = 0;
		for (int const &x : mp_aItems) // C control (array member)
		{
			co_await fg_Suspend();
			Sum += x; // C control
		}
		co_return Sum;
	}
	TCFuture<int> f_LoopVector()
	{
		int Sum = 0;
		for (int const &x : mp_Ints) // C control (owner)
		{
			co_await fg_Suspend();
			Sum += x; // C control
		}
		co_return Sum;
	}
	TCVector<CEntry> const mp_Fixed;
	TCVector<int> const mp_Ints;
	int const mp_aItems[3] = {};
};
