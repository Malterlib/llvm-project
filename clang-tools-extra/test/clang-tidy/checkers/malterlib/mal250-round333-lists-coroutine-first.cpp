// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_F'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_F'}}" -- -I %S/Inputs

// Round 333, thread-local finding 1: the shared summaries whose content
// depends on the running check's ThreadLocalFunctions are keyed by them:
// both checks run together give what each gives alone, with the list on
// either check, the coroutine first (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CData { int m_Value; };
struct CPlain { int m_Value; };
inline thread_local CPlain t_X;
DMibReturnsGivenThreadLocal CPlain *fg_F(int _ID, DMibReturnsPart() CPlain *_p);
CPlain *fg_G(CPlain *_p) { return fg_F(1, _p); }
TCFuture<int> fg_Co()
{
	CPlain *p = fg_G(&t_X);
	co_await fg_Suspend();
	co_return p->m_Value; // W in coroutine-thread-local-reference when it lists fg_F
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data{{.*}}
}
CPlain *g_pStored;
void fg_Store() { g_pStored = fg_G(&t_X); } // W in thread-local-storage when it lists fg_F (lost with both checks by d4c2d57ed50d)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the variable 'g_pStored'{{.*}}
