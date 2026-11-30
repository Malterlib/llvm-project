// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost lines 338 b7:10, 12: annotated condition variables of
// loops and a switch, given what may not be static after a loop that ends on
// null (CONTRACTS.md §2.5.0).
#include "malterlib-actor-phase.h"
struct CData { int m_X = 0; };
CData *fg_Heap();
void fg_Cond()
{
	if (DMibStaticStorage CData const *p = fg_Heap()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)p;
	while (DMibStaticStorage CData const *q = fg_Heap()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)q;
	for (int i = 0; DMibStaticStorage CData const *r = fg_Heap(); ++i) // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'r' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)r;
	switch (DMibStaticStorage CData const *s = fg_Heap(); s != nullptr) // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
	{
	default: break;
	}
}
