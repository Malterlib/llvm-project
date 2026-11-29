// RUN: %check_clang_tidy -check-suffix=LISTED -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=LISTED -std=c++23-or-later %s malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=LISTED -std=c++23-or-later %s malterlib-coroutine-thread-local-reference,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=OTHER -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=OTHER -std=c++23-or-later %s malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=OTHER -std=c++23-or-later %s malterlib-coroutine-thread-local-reference,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_Slot'}}" -- -I %S/Inputs

// Round 342, thread-local finding 1: the shared flow cache as a whole is kept
// per ThreadLocalFunctions list: what malterlib-thread-local-storage reports
// with fg_Slot on its own list (LISTED) or only on the other check's (OTHER)
// is the same alone and beside the other check, in either order.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
struct CHolder { CPlain *m_p; int m_i; };
thread_local CPlain t_X;
CPlain *g_p;
DMibReturnsGivenThreadLocal CPlain **fg_Slot(DMibReturnsPart() CHolder *_p);
struct CMyActor : public CActor
{
	TCFuture<int> f_F() { CHolder Local{}; *fg_Slot(&Local) = &t_X; g_p = Local.m_p; co_await fg_Suspend(); co_return 0; }
// CHECK-MESSAGES-LISTED: :[[@LINE-1]]:60: warning: a pointer to thread-local data is stored in what the expression refers to{{.*}}
// CHECK-MESSAGES-LISTED: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
// CHECK-MESSAGES-OTHER: :[[@LINE-3]]:60: warning: a pointer to thread-local data is stored in what the expression refers to{{.*}}
};
