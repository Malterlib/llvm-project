// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, thread-local finding 1, the D consequence of stable finding 1
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext = nullptr; };
thread_local CPlain t_Plain;
thread_local CPlain *t_pShared = nullptr;
CPlain *g_pGlobal = nullptr;
DMibReturnsGivenThreadLocal CPlain *fg_ForThread(int _ThreadID);
CPlain *fg_Load(DMibReturnsPart() CPlain *const &_rpSlot);
DMibReturnsThreadLocal CPlain *fg_Shared()
{
	return fg_Load(t_pShared); // W (not reported by 7424ffa413ed) the pointer stored, not thread-local data
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Shared' is declared to return thread-local data{{.*}}
}
void fg_StoreThrough()
{
	t_pShared = g_pGlobal;
	fg_Shared()->m_pNext = &t_Plain; // C fg_Shared is declared to give the calling thread's data
}
DMibReturnsGivenThreadLocal CPlain *fg_GivenLoad(int _ThreadID)
{
	return fg_Load(fg_ForThread(_ThreadID)->m_pNext); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_GivenLoad' is declared to return thread-local data{{.*}}
}
