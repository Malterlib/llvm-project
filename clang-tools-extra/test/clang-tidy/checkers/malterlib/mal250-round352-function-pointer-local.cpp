// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, thread-local finding 1: list D and the annotation credit take
// the function a local function pointer holds from the shared tracked-local
// routine: a call through it is a call of an annotated function only when
// every value that reaches it is such a function; one changed through a
// reference bound by braces or a reference member of an aggregate isn't
// (lines marked // W must warn in one of the checks, // C must stay clean in
// both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; CPlain *m_pNext; };
thread_local CPlain t_X;
CPlain g_Shared;
CPlain &fg_Shared() { return g_Shared; }
DMibReturnsThreadLocal CPlain &fg_TL() { return t_X; }
DMibReturnsThreadLocal CPlain &fg_TL2() { return t_X; }
using FGet = CPlain &(*)();
struct CRef { FGet &m_r; };
DMibReturnsThreadLocal CPlain &fg_Braces()
{
	FGet fGet = &fg_TL;
	FGet &rfGet{fGet};
	rfGet = &fg_Shared;
	return fGet(); // W (not reported by d30e1c652e01): changed through a reference bound by braces
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_Braces' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but {{.*}}
}
DMibReturnsThreadLocal CPlain &fg_Aggregate()
{
	FGet fGet = &fg_TL;
	CRef Ref{fGet};
	Ref.m_r = &fg_Shared;
	return fGet(); // W (not reported by d30e1c652e01): changed through a reference member of an aggregate
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_Aggregate' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), b{{.*}}
}
DMibReturnsThreadLocal CPlain &fg_Assigned(bool _b)
{
	FGet fGet = &fg_TL;
	if (_b)
		fGet = &fg_Shared;
	return fGet(); // W another function can reach
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_Assigned' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), bu{{.*}}
}
DMibReturnsThreadLocal CPlain &fg_Same(bool _b)
{
	FGet fGet = &fg_TL;
	if (_b)
		fGet = &fg_TL;
	return fGet(); // W (as d30e1c652e01, fails closed): the routine can't tell inside the body's own summary, and an assigned local's initializer isn't trusted
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_Same' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but wh{{.*}}
}
DMibReturnsThreadLocal CPlain &fg_Plain()
{
	FGet fGet = &fg_TL;
	return fGet(); // C
}
void fg_Store() { fg_Braces().m_pNext = &t_X; } // C as a call of an annotated function
TCFuture<int> fg_Credit(bool _b)
{
	FGet fGet = &fg_Shared;
	if (_b)
		fGet = &fg_TL;
	CPlain *p = &fGet();
	co_await fg_Suspend();
	co_return p->m_Value; // C (as d30e1c652e01): values of different functions prove nothing, the credit not given (a limit, recorded)
}
