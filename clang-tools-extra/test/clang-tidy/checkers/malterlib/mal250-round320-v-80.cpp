// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-80: no const-twin allowance for a DMibStaticStorage slot. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
void fg_Mutate(int *&_p, int *_pTo);
void fg_Mutate(int *const &_p, int *_pTo);
void fg_NoTwin(int *&_p, int *_pTo);
void fg_X(DMibStaticStorage int *pAnnotated)
{
	int Local = 0;
	fg_Mutate(pAnnotated, &Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'pAnnotated' is declared to point to what has static storage duration (DMibStaticStorage), but is ch{{.*}}
	fg_NoTwin(pAnnotated, &Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'pAnnotated' is declared to point to what has static storage duration (DMibStaticStorage), but is ch{{.*}}
}
