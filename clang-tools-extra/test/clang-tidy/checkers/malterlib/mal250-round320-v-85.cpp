// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-85: a comparison writing through a by-value int ** argument. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CTag {};
inline int g_Local;
bool operator == (CTag, int **_ppOut);
void fg_X(DMibStaticStorage int *pAnnotated)
{
	(void)(CTag{} == &pAnnotated); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'pAnnotated' is declared to point to what has static storage{{.*}}
	(void)operator == (CTag{}, &pAnnotated); // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'pAnnotated' is declared to point to what has static storage{{.*}}
}
