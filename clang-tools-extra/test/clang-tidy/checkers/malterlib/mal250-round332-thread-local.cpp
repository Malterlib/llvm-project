// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_ListedGiven;fg_ListedPlain;fg_ListedCalling;fg_ListedForThread'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_ListedGiven;fg_ListedPlain;fg_ListedCalling;fg_ListedForThread'}}" -- -I %S/Inputs

// Round 332, thread-local findings 1 and 2 (lines marked // W must warn in
// one of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CData { int m_Value; };
struct CPlain { int m_Value; };
CPlain g_Shared;
inline thread_local CPlain t_X;

// 1: an inline-asm operand makes a tracked local prove nothing.
DMibReturnsThreadLocal CPlain *fg_Asm()
{
	CPlain *p = &t_X;
	asm("" : "=r"(p) : "r"(&g_Shared));
	return p; // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_Asm' is declared to return thread-local data{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_AsmReadWrite()
{
	CPlain *p = &t_X;
	asm("" : "+r"(p));
	return p; // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_AsmReadWrite' is declared to return thread-local data{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_NoAsm()
{
	CPlain *p = &t_X;
	return p; // C
}

// 2: a function still listed has no thread annotations; the listed rule
// applies, as to its unannotated twin.
DMibReturnsGivenThreadLocal CData &fg_ListedGiven();
CData &fg_ListedPlain();
DMibReturnsThreadLocal CData &fg_ListedCalling(int _ThreadID);
CData &fg_ListedForThread(int _ThreadID);
CData *g_pData;
void fg_Store()
{
	g_pData = &fg_ListedGiven(); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = &fg_ListedPlain(); // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
}
TCFuture<int> fg_Hold()
{
	CData *pA = &fg_ListedGiven();
	CData *pB = &fg_ListedPlain();
	co_await fg_Suspend();
	co_return pA->m_Value + pB->m_Value; // W each (pA not reported by e07b8e655b6f)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'pA' refers to thread-local data{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:26: warning: 'pB' refers to thread-local data{{.*}}
}
DMibReturnsThreadLocal inline CData &fg_Calling() { return fg_ListedGiven(); } // C (reported by e07b8e655b6f)
DMibReturnsThreadLocal inline CData &fg_CallingTwin() { return fg_ListedPlain(); } // C
DMibReturnsGivenThreadLocal inline CData &fg_ForThread(int _ThreadID) { return fg_ListedCalling(_ThreadID); } // C (reported by e07b8e655b6f)
DMibReturnsGivenThreadLocal inline CData &fg_ForThreadTwin(int _ThreadID) { return fg_ListedForThread(_ThreadID); } // C
