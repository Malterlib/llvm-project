// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 12, CONTRACTS.md §5.14: a function the lowering refuses, whose
// body the DMibStaticStorage rule needs, gets ONE warning of the check at the
// refused construct and nothing else; NOLINT in each of its forms suppresses
// it. A refused function no rule needs is refused silently.
#include "malterlib-actor-phase.h"
static int const g_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
int *fg_Plain();

void fg_Warned()
{
	void *pLabel = &&Label;
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_Warned' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or credited (DMibStaticStorage, DMibReturnsPart) [malterlib-actor-phase]{{.*}}
Label:
	fg_Need(fg_Plain()); // nothing else is reported in it
	(void)pLabel;
}

void fg_NoLint()
{
	void *pLabel = &&Label; // NOLINT
Label:
	fg_Need(&g_X);
	(void)pLabel;
}

void fg_NoLintCheck()
{
	void *pLabel = &&Label; // NOLINT(malterlib-actor-phase)
Label:
	fg_Need(&g_X);
	(void)pLabel;
}

void fg_NoLintNextLine()
{
	// NOLINTNEXTLINE
	void *pLabel = &&Label;
Label:
	fg_Need(&g_X);
	(void)pLabel;
}

// NOLINTBEGIN
void fg_NoLintBegin()
{
	void *pLabel = &&Label;
Label:
	fg_Need(&g_X);
	(void)pLabel;
}
// NOLINTEND

void fg_Silent()
{
	void *pLabel = &&Label;
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_Silent' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verifi{{.*}}
Label:
	(void)pLabel;
}
