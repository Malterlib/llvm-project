// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, thread-local findings 1 and 2 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext = nullptr; };
thread_local CPlain t_Plain;
thread_local CPlain *t_pShared = nullptr;
thread_local CPlain *t_apShared[2] = {};
DMibReturnsGivenThreadLocal CPlain *fg_ForThread(int _ThreadID);
// 1: a conditional of a tracked local keeps its load: the arms are the
// pointers stored, not the slots.
DMibReturnsThreadLocal CPlain *fg_Loaded(bool _b)
{
	CPlain *p = _b ? t_pShared : t_pShared;
	return p; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Loaded' is declared to return thread-local data{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_Chosen()
{
	CPlain *p = true ? t_pShared : t_pShared;
	return p; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Chosen' is declared to return thread-local data{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_Elements(bool _b)
{
	CPlain *p = _b ? t_apShared[0] : t_apShared[1];
	return p; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Elements' is declared to return thread-local data{{.*}}
}
DMibReturnsGivenThreadLocal CPlain *fg_GivenLoaded(bool _b, int _ThreadID)
{
	CPlain *p = _b ? fg_ForThread(_ThreadID)->m_pNext : fg_ForThread(_ThreadID)->m_pNext;
	return p; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_GivenLoaded' is declared to return thread-local data{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_Locals(bool _b)
{
	CPlain *p0 = &t_Plain;
	CPlain *p = _b ? p0 : p0;
	return p; // C (reported by f96f1eb2df4c)
}
// 2: a callee declared DMibReturnsGivenThreadLocal gives the given thread's
// data; its DMibReturnsPart parts aren't followed for thread purposes.
DMibReturnsGivenThreadLocal CPlain *fg_GivenPart(DMibReturnsPart() CPlain *_pPart, int _ThreadID);
DMibReturnsThreadLocal CPlain *fg_ThroughGivenPart()
{
	return fg_GivenPart(&t_Plain, 1); // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ThroughGivenPart' is declared to return thread-local data{{.*}}
}
void fg_StoreThroughGivenPart()
{
	fg_GivenPart(&t_Plain, 1)->m_pNext = &t_Plain; // W (not reported by f96f1eb2df4c) the given thread's storage, not this thread's
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the member 'm_pNext'{{.*}}
}
void fg_StoreThroughForThread()
{
	fg_ForThread(1)->m_pNext = &t_Plain; // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a pointer to thread-local data is stored in the member 'm_pNext'{{.*}}
}
