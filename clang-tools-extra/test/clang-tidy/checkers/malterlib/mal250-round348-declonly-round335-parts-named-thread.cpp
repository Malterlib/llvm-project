// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round335-parts-named-thread.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 335, thread-local finding 1: a callee that names DMibReturnsPart
// parts never stops the walk before they are added, also when its object
// is of a named thread; each next to the argument written directly (lines
// marked // W must warn in one of the two checks, // C must stay clean in
// both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CData
{
	int m_x;
	CData *f_Pick(DMibReturnsPart() CData *_p);
	virtual CData *f_PickVirtual(DMibReturnsPart() CData *_p) ;
	CData *f_PickPlain(CData *_p);
};
DMibReturnsGivenThreadLocal CData *fg_Given(int _Thread);
thread_local CData t_Data;
CData g_Data;
struct CStore
{
	CData *m_p;
	void f_Set()
	{
		m_p = &t_Data; // W the argument written directly
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
		m_p = fg_Given(1)->f_Pick(&t_Data); // W (not reported by 023bd083b264) declaration only
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
		m_p = fg_Given(1)->f_PickVirtual(&t_Data); // W (not reported by 023bd083b264) virtual
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
		m_p = g_Data.f_Pick(&t_Data); // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
		m_p = fg_Given(1)->f_PickPlain(&t_Data); // C no annotation: as before
	}
};
TCFuture<int> fg_Direct() { CData *p = &t_Data; co_await fg_Suspend(); co_return p->m_x; } // W the argument written directly
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:82: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_ViaGiven() { CData *p = fg_Given(1)->f_Pick(&t_Data); co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 023bd083b264) declaration only
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:105: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_ViaVirtual() { CData *p = fg_Given(1)->f_PickVirtual(&t_Data); co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 023bd083b264) virtual
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:114: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
