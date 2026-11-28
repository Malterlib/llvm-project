// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference,malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 330, stable finding 1: the value of a local at a use is memoized per
// (local, use), bounded by the pairs; the reviewer's parse loop, four arms
// `p = p + k` in a while, in the credit and in lists B and E (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR330 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T const *f_GetArray() const; }; }
inline int g_aStatic[64];
thread_local int t_aValues[64];
// CAR: the credit through a stable buffer.
struct CParse : CPhaseActor
{
	TCFuture<int> f_Parse(int n)
	{
		int const *p = mp_Fixed.f_GetArray();
		while (n-- > 0)
		{
			if (n == 1) p = p + 1;
			else if (n == 2) p = p + 2;
			else if (n == 3) p = p + 3;
			else p = p + 4;
		}
		co_await fg_Suspend();
		co_return *p; // C (did not finish in 60 s at c921b064707b)
	}
	DMibSetInConstructor NR330::TCVector<int> const mp_Fixed;
	DMibStaticStorage int const *m_pStatic = nullptr;
	// B: a static pointer stepped.
	void f_Static(int n)
	{
		int const *p = &g_aStatic[0];
		while (n-- > 0)
		{
			if (n == 1) p = p + 1;
			else if (n == 2) p = p + 2;
			else if (n == 3) p = p + 3;
			else p = p + 4;
		}
		m_pStatic = p; // C
	}
};
// E: a part stepped.
int const *fg_Part(DMibReturnsPart() int const *_pArray, int n)
{
	int const *p = _pArray;
	while (n-- > 0)
	{
		if (n == 1) p = p + 1;
		else if (n == 2) p = p + 2;
		else if (n == 3) p = p + 3;
		else p = p + 4;
	}
	return p; // C (reported by c921b064707b, the cycle cut by depth)
}
