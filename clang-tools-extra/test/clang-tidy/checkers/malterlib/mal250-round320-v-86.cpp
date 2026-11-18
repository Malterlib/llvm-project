// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-86: an omitted aggregate field with a default member initializer. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
inline int g;
struct CS { DMibStaticStorage int *m_p = &g; int m_N; };
struct CN { DMibStaticStorage char const *m_pSql = nullptr; int m_N; };
void fg_X()
{
	CS A{}; // C
	CS B{.m_N = 7}; // C
	CS C{&g, 7}; // C
	CN D{.m_N = 1}; // C
	CN E{}; // C
	int Local = 0;
	CS F{&Local, 7}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	(void)A; (void)B; (void)C; (void)D; (void)E; (void)F;
}
