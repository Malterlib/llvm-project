// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 330, stable finding 1: the parse loop in list D, memoized per (local,
// use) (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR330 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T const *f_GetArray() const; }; }
inline int g_aStatic[64];
thread_local int t_aValues[64];
// D: thread-local data stepped.
DMibReturnsThreadLocal int *fg_Local(int n)
{
	int *p = &t_aValues[0];
	while (n-- > 0)
	{
		if (n == 1) p = p + 1;
		else if (n == 2) p = p + 2;
		else if (n == 3) p = p + 3;
		else p = p + 4;
	}
	return p; // W list D lists no step
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Local' is declared to return thread-local data{{.*}}
}
