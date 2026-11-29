// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, found by the widened differential: the origin flow evaluates
// each operand once, whatever levels read it; 64 nested parentheses around a
// use were evaluated once per path (neither 69332a8f6a53 nor the pre-work
// build finished in 20 s). The run must end; nothing is reported.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
inline int g_Value;
inline int const &g_rValue = g_Value;
namespace NReview
{
	template <class T> struct TCVector
	{
		T const *f_Find(T const &_Fallback) const { return &_Fallback; }
	};
}
struct CTest : CActor
{
	TCFuture<int> f_Deep()
	{
		int const *pA = mp_Frozen.f_Find((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((g_rValue))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
		co_await fg_Suspend();
		co_return *pA;
	}
	TCFuture<int> f_Shallow()
	{
		int const *pB = mp_Frozen.f_Find(g_rValue);
		co_await fg_Suspend();
		co_return *pB;
	}
	NReview::TCVector<int> const mp_Frozen;
};
