// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-88: a mutable lambda's by-copy capture is its own copy. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
void fg_Keep(DMibStaticStorage int *_p);
void fg_X(DMibStaticStorage int *_p)
{
	int Local = 0;
	[_p, &Local]() mutable { _p = &Local; }(); // C (round 321 rewrite: B: the copy is not the annotated declaration)
	[_p, &Local]() mutable
	{
		_p = &Local; // C (round 321 rewrite: B: the copy is not the annotated declaration)
		fg_Keep(_p); // W (round 321 rewrite: B: a capture of a mutable lambda is not proven)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	}();
	[Copy = _p, &Local]() mutable
	{
		Copy = &Local; // C
		fg_Keep(Copy); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	}();
	[_p]() { fg_Keep(_p); }(); // C
	[Copy = _p]() { fg_Keep(Copy); }(); // C
}
