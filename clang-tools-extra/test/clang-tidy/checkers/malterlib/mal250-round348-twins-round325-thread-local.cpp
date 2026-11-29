// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round325-thread-local.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
	DMibReturnsPart() CPlain *f_Get() { static thread_local CPlain s_Plain; return &s_Plain; }
	CPlain *f_Twin() { static thread_local CPlain s_Plain; return &s_Plain; }
};
void fg_Parts(CHolds &Data)
{
	g_pKept = Data.f_Get(); // W (not reported by 089697b9a0c8)
	g_pKept = Data.f_Twin(); // W
}

// 2: (moot in round 326) a result annotation on a coroutine is a misuse,
// reported at the declaration and credited nowhere.
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoTracked()
{
	CPlain *p = &fg_Counter();
	co_return p; // C
}
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoShared()
{
	CPlain *p = &g_Shared;
	co_return p; // C (round 326: a result annotation on a coroutine is a misuse, credited nowhere)
}

// 3: a callee with both annotations is proven by its thread-local one.
DMibReturnsThreadLocal CPlain *fg_Both( CPlain *_p);
DMibReturnsThreadLocal CPlain *fg_CallsBoth()
{
	return fg_Both(&g_Shared); // C
}
DMibReturnsThreadLocal CPlain *fg_PartOnly( CPlain *_p);

// 4: (moot in round 326) an awaited coroutine gives nothing by its result
// annotations, which are a misuse.
DMibReturnsGivenThreadLocal TCFuture<CData *> fg_CoGivenData(int _ThreadID);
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
	g_pData = fg_GivenData(1); // C
	co_return 0;
}
