// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 325, thread-local finding 4 of coroutine-thread-local-reference,
// moot in round 326: an awaited coroutine gives nothing by its result
// annotations, a misuse (lines marked // W must warn, // C must stay
// clean). The snapshot binary of 089697b9a0c8 reported p.
#include "malterlib-actor-phase.h"
struct CData { int m_Value; };
TCFuture<int> fg_Suspend();
DMibReturnsGivenThreadLocal TCFuture<CData *> fg_CoGivenData(int _ThreadID);
DMibReturnsGivenThreadLocal CData *fg_GivenData(int _ThreadID);
TCFuture<int> fg_AwaitGiven()
{
	CData *p = co_await fg_CoGivenData(1);
	CData *q = fg_GivenData(1);
	co_await fg_Suspend();
	co_return p->m_Value + q->m_Value; // W (round 326: a result annotation on a coroutine is a misuse, credited nowhere) (reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data of the thread that ran befor{{.*}}
}
DMibReturnsThreadLocal CData *fg_CallingData();
TCFuture<int> fg_Calling()
{
	CData *p = fg_CallingData();
	co_await fg_Suspend();
	co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data of the thread that ran befor{{.*}}
}
