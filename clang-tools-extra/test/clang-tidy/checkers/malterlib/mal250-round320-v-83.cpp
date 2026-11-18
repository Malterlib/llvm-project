// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-83: an actor call into an annotated reference parameter binds to the transport's copy. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
int g_Value;
void fg_Keep(DMibStaticStorage int const *_p);
struct CA : CActor
{
	int f_Stash(DMibStaticStorage int const &_r) // W (round 321, V64: a misuse, reported at the declaration and credited nowhere)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_r' is declared to point to what has static storage duratio{{.*}}
	{
		fg_Keep(&_r); // W (an annotated reference parameter of an actor member function is not a static root)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duratio{{.*}}
		return 0;
	}
	int f_StashPointer(DMibStaticStorage int const *_p)
	{
		fg_Keep(_p); // C
		return 0;
	}
};
void fg_Queue(TCActor<CA> _Actor)
{
	_Actor(&CA::f_Stash, g_Value); // C (reported at the declaration)
	_Actor(&CA::f_StashPointer, &g_Value); // C
}
