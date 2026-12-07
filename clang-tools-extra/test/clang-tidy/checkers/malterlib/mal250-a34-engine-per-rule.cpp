// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=STATIC --implicit-check-not="warning:"
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --allow-empty --check-prefix=TL-NEW

// Assignment 34, item 0, as it is since the old engine was removed (Assignment 54 item 3b): every rule is the new
// engine's; it runs per RULE, for the rules whose annotations the translation unit declares (the shortcut, keyed by
// each rule's own annotations), and warns a function it doesn't analyse for those rules only.
// STATIC: exclusion-engine ran
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain g_X;
thread_local CPlain t_X;
void fg_Need(DMibStaticStorage CPlain const *_p);
void fg_Static() { fg_Need(&g_X); }
// Only the new engine warns of a function it doesn't analyse: it runs for the static-storage rule when that rule is
// the new engine's (also by default), not for the entries rule (nothing in this translation unit is annotated for it);
// the thread-local rule has only the roots of the functions carrying its annotation (SOLVER.md §9f).
int fg_Refused(int _i)
{
	void *pLabel = &&Done;
	goto *pLabel;
Done:
	return _i;
}
// STATIC: :[[@LINE-5]]:17: warning: 'fg_Refused' is not analysed by the malterlib checks because it uses the address of a label
// TL-NEW-NOT: :[[@LINE-6]]:17: warning:
// The new engine reads `__builtin_addressof(t_X)` as `&t_X` (REDESIGN-BRIEF.md, decisions after Assignment 31, D6).
DMibReturnsThreadLocal CPlain *fg_Addressof() { return __builtin_addressof(t_X); }
// TL-NEW-NOT: warning:
