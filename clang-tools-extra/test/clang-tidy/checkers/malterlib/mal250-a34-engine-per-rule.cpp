// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=STATIC --implicit-check-not="warning:"
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage', malterlib-actor-phase.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=STATIC --implicit-check-not="warning:"
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --allow-empty --check-prefix=TL-NEW
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.NewEngineRules: 'DMibReturnsGivenThreadLocal'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --allow-empty --check-prefix=TL-NEW

// Assignment 34, item 0: the engine is selected per RULE. `Engine` (old, new, both), when given, decides every rule of
// the check that has an old engine alike (the gates use it); when it isn't, the rules named in `NewEngineRules`
// (annotation names separated by `;`; a rule is named by any of its annotations) are the new engine's and every other
// rule with an old engine the old engine's. Only the members that never change still have one: DMibStaticStorage,
// DMibActorEntriesOf, list D and the others are the new engine's under any option (their old engines were removed, with
// the RUN lines that selected them here). The first RUN line (no option) behaves as the static-storage one, the
// thread-local check's lines as its new engine.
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
// The old engine reports `__builtin_addressof(t_X)` (a call of an unannotated builtin); the new engine reads it as `&t_X`
// (REDESIGN-BRIEF.md, decisions after Assignment 31, D6).
DMibReturnsThreadLocal CPlain *fg_Addressof() { return __builtin_addressof(t_X); }
// TL-NEW-NOT: warning:
