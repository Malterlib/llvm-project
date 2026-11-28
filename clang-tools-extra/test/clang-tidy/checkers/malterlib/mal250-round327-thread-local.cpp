// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 327, thread-local findings 1 and 2 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CData { int m_Value; };
DMibReturnsGivenThreadLocal CData *fg_For(int _ThreadID);
// 1: in the given-thread form a callee declared to give the calling thread's
// data is never proven, also beside DMibReturnsPart; both thread annotations
// on one declaration are a misuse, credited as neither.
DMibReturnsThreadLocal CData *fg_Both(DMibReturnsPart() CData *_pData);
DMibReturnsThreadLocal DMibReturnsGivenThreadLocal CData *fg_Dual(int _ThreadID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'fg_Dual' is declared both DMibReturnsThreadLocal and DMibReturnsGivenThreadLocal, which is a misuse{{.*}}
DMibReturnsGivenThreadLocal CData *fg_GivenThroughBoth(int _ThreadID)
{
	return fg_Both(fg_For(_ThreadID)); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_GivenThroughBoth' is declared to return thread-local data of the thread its arguments name{{.*}}
}
DMibReturnsGivenThreadLocal CData *fg_GivenThroughDual(int _ThreadID)
{
	return fg_Dual(_ThreadID); // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_GivenThroughDual' is declared to return thread-local data of the thread its arguments name{{.*}}
}
DMibReturnsGivenThreadLocal CData *fg_Given(int _ThreadID)
{
	return fg_For(_ThreadID); // C
}
// 2: the coroutine misuse of a template whose result type is dependent,
// decided on the instantiation.
template <typename t_CData>
DMibReturnsThreadLocal TCFuture<t_CData *> fg_Co() { co_return nullptr; } // W (not reported by e4550d16414b)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'fg_Co' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a misuse{{.*}}
inline auto g_Co = fg_Co<CData>();
