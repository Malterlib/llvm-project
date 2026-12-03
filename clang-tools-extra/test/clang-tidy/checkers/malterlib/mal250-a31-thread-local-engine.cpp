// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new, malterlib-thread-local-storage.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=RAN
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new, malterlib-thread-local-storage.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs -DNO_ANNOTATION 2>/dev/null | FileCheck %s --check-prefix=SKIPPED
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=NEW --implicit-check-not="warning:"
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: both}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=BOTH

// Assignment 31 (CONTRACTS.md §2.8, SOLVER.md §9d): list D on the new core is verified by malterlib-thread-local-storage
// under its own option `Engine` (old, new, both). The engine runs only in a translation unit that declares a function
// with one of this rule's annotations (the shortcut, keyed by this rule's annotations); a function it can't analyse is
// warned once by this check, which a NOLINT suppresses; under `both` each difference between the engines is a report.
// RAN: exclusion-engine ran
// SKIPPED: exclusion-engine not run: the translation unit declares nothing this rule verifies
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain g_Shared;
#ifndef NO_ANNOTATION
DMibReturnsThreadLocal CPlain *fg_Unproven() { return &g_Shared; }
// NEW: :[[@LINE-1]]:55: warning: 'fg_Unproven' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal)
DMibReturnsThreadLocal CPlain *fg_Proven() { return &t_X; }
#endif
// A function the lowering refuses (an indirect goto) that carries no annotation of the rule: not warned, the rule has
// only the roots of the functions carrying its annotation (SOLVER.md §9f).
int fg_Refused(int _i)
{
	void *pLabel = &&Done;
	goto *pLabel;
Done:
	return _i;
}
// NEW-NOT: :25:17: warning:
int fg_RefusedSuppressed(int _i)
{
	void *pLabel = &&Done; // NOLINT(malterlib-thread-local-storage)
	goto *pLabel;
Done:
	return _i;
}
#ifndef NO_ANNOTATION
// A function pointer local: the one function every store names.
DMibReturnsThreadLocal CPlain *fg_ThreadPointer();
DMibReturnsThreadLocal CPlain *fg_ThroughLocal()
{
	CPlain *(*pFunction)() = &fg_ThreadPointer;
	return pFunction();
}
#endif
// BOTH-NOT: :25:17: warning:
#ifndef NO_ANNOTATION
// A function carrying the annotation that the lowering refuses: warned, once, naming the rule.
DMibReturnsThreadLocal CPlain *fg_RefusedAnnotated(int _i)
{
	void *pLabel = &&Done;
// NEW: :[[@LINE-1]]:17: warning: 'fg_RefusedAnnotated' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or credited (DMibReturnsThreadLocal)
// BOTH: :[[@LINE-2]]:17: warning: engine difference (DMibReturnsThreadLocal): the new engine reports 'fg_RefusedAnnotated' here (not analysed)
	goto *pLabel;
Done:
	return _i ? &t_X : nullptr;
}
#endif
