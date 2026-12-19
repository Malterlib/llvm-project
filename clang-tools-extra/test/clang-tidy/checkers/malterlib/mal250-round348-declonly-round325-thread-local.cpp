// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round325-thread-local.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 325, thread-local findings 1 to 4 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
struct CData { int m_Value; };
CPlain *g_pKept;
CPlain g_Shared;
DMibReturnsThreadLocal CPlain &fg_Counter();
TCFuture<int> fg_Suspend();

// 1: DMibReturnsPart only adds; what the body gives is still told.
struct CHolds
{
	DMibReturnsPart() CPlain *f_Get() ;
	CPlain *f_Twin() { static thread_local CPlain s_Plain; return &s_Plain; }
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-loca{{.*}}
};
void fg_Parts(CHolds &Data)
{
	g_pKept = Data.f_Get(); // W (not reported by 089697b9a0c8)
	g_pKept = Data.f_Twin(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pKept', which can outlive the {{.*}}
}

// 2: (moot in round 326) a result annotation on a coroutine is a misuse,
// reported at the declaration and credited nowhere.
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoTracked()
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'fg_CoTracked' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a m{{.*}}
{
	CPlain *p = &fg_Counter();
	co_return p; // C
}
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoShared()
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'fg_CoShared' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a mi{{.*}}
{
	CPlain *p = &g_Shared;
	co_return p; // C (round 326: a result annotation on a coroutine is a misuse, credited nowhere)
}

// 3: a callee with both annotations is proven by its thread-local one.
DMibReturnsThreadLocal CPlain *fg_Both(DMibReturnsPart() CPlain *_p);
DMibReturnsThreadLocal CPlain *fg_CallsBoth()
{
	return fg_Both(&g_Shared); // C
}
DMibReturnsThreadLocal CPlain *fg_PartOnly(DMibReturnsPart() CPlain *_p);

// 4: (moot in round 326) an awaited coroutine gives nothing by its result
// annotations, which are a misuse.
DMibReturnsGivenThreadLocal TCFuture<CData *> fg_CoGivenData(int _ThreadID) { co_return nullptr; }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'fg_CoGivenData' is a coroutine declared DMibReturnsGivenThreadLocal, which on a coroutine{{.*}}
DMibReturnsGivenThreadLocal CData *fg_GivenData(int _ThreadID);
TCFuture<int> fg_AwaitGiven()
{
	CData *p = co_await fg_CoGivenData(1);
	CData *q = fg_GivenData(1);
	co_await fg_Suspend();
	co_return p->m_Value + q->m_Value; // C
}
CData *g_pData;
TCFuture<int> fg_KeepGiven()
{
	g_pData = co_await fg_CoGivenData(1); // W (round 326: a result annotation on a coroutine is a misuse, credited nowhere)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData', which can outlive the {{.*}}
	g_pData = fg_GivenData(1); // C
	co_return 0;
}
