// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U4): a loop on an annotated declaration's
// value ends when it is null; what follows is reached.
#include "malterlib-actor-phase.h"
struct CData { int m_X = 0; };
CData *fg_Heap();
void fA()
{
	while (DMibStaticStorage CData const *q = fg_Heap())
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)q;
	for (int i = 0; DMibStaticStorage CData const *r = fg_Heap(); ++i)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'r' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)r;
}
void fB()
{
	for (int i = 0; DMibStaticStorage CData const *r = fg_Heap(); ++i)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'r' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)r;
}
void fC()
{
	while (DMibStaticStorage CData const *q = fg_Heap())
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)q;
	CData L;
	DMibStaticStorage CData const *x = &L;
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'x' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
	(void)x;
}
void fD(CData *_p)
{
	while (_p)
		;
	CData L;
	DMibStaticStorage CData const *x = &L;
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'x' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
	(void)x;
}
void fE()
{
	while (fg_Heap())
		;
	CData L;
	DMibStaticStorage CData const *x = &L;
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'x' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
	(void)x;
}
