// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain

// Round 348: the twins of mal250-round335-parts-named-thread.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
	CData *f_Pick( CData *_p);
	virtual CData *f_PickVirtual( CData *_p) { return _p; }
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
		m_p = fg_Given(1)->f_Pick(&t_Data); // W (not reported by 023bd083b264) declaration only
		m_p = fg_Given(1)->f_PickVirtual(&t_Data); // W (not reported by 023bd083b264) virtual
		m_p = g_Data.f_Pick(&t_Data); // W
		m_p = fg_Given(1)->f_PickPlain(&t_Data); // C no annotation: as before
	}
};
TCFuture<int> fg_Direct() { CData *p = &t_Data; co_await fg_Suspend(); co_return p->m_x; } // W the argument written directly
TCFuture<int> fg_ViaGiven() { CData *p = fg_Given(1)->f_Pick(&t_Data); co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 023bd083b264) declaration only
TCFuture<int> fg_ViaVirtual() { CData *p = fg_Given(1)->f_PickVirtual(&t_Data); co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 023bd083b264) virtual
