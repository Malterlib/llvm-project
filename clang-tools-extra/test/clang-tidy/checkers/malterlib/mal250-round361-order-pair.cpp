// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, static-storage finding 1: what a namespace-scope reference is
// bound to is decided once, at depth 0 of the reference alone, and never
// kept when a depth limit cut it off; the answer is the same in both orders
// of the code (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
inline int g_Value;
inline int const &g_rValue = g_Value;
inline int const &g_rOther = g_Value;
namespace NR361O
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
		int const *pA = mp_Frozen.f_Find(((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((g_rValue)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
		co_await fg_Suspend();
		co_return *pA; // C (reported by 69332a8f6a53 in this order)
	}
	TCFuture<int> f_Shallow()
	{
		int const *pB = mp_Frozen.f_Find(g_rValue);
		co_await fg_Suspend();
		co_return *pB; // C (reported by 69332a8f6a53 in this order)
	}
	TCFuture<int> f_ShallowFirst()
	{
		int const *pB = mp_Frozen.f_Find(g_rOther);
		co_await fg_Suspend();
		co_return *pB; // C: the same in the other order
	}
	TCFuture<int> f_DeepAfter()
	{
		int const *pA = mp_Frozen.f_Find(((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((g_rOther)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
		co_await fg_Suspend();
		co_return *pA; // C: the same in the other order
	}
	NR361O::TCVector<int> const mp_Frozen;
};
