// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The second rules review's D9: the given form of DMibReturnsGivenThreadLocal follows a local made only from the
// function's own parameter through every store into it; a local reached again on another way (a diamond, also a
// local's initializer, which is one of its stores and its initializer both) is the answer it was given, not a cycle.
// A cycle (a local stored from itself through another) still proves nothing. Lines marked C must stay clean, W warn.
#include "malterlib-actor-phase.h"
namespace NDiamond
{
	DMibReturnsGivenThreadLocal void *fg_Get(int _Thread, int _iStorage);

	DMibReturnsGivenThreadLocal void *fg_Chain(int _Thread) { int x = _Thread; int y = x; return fg_Get(y, 0); } // C
	DMibReturnsGivenThreadLocal void *fg_Diamond(int _Thread, bool _b) { int x = _Thread; int y = x; int z = x; return fg_Get(_b ? y : z, 0); } // C
	DMibReturnsGivenThreadLocal void *fg_Twice(int _Thread, bool _b) { int x = _Thread; return fg_Get(_b ? x : x, 0); } // C
	DMibReturnsGivenThreadLocal void *fg_DiamondWrong(int _Thread, bool _b) { int x = _Thread; int y = x; int z = -x; return fg_Get(_b ? y : z, 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'fg_DiamondWrong' is declared to return thread-local data of the thread its arguments name{{.*}}
	DMibReturnsGivenThreadLocal void *fg_ChainChanged(int _Thread) { int x = _Thread; int y = x; x = 1; return fg_Get(y, 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'fg_ChainChanged' is declared to return thread-local data of the thread its arguments name{{.*}}
	DMibReturnsGivenThreadLocal void *fg_Cycle(int _Thread) { int x = _Thread; int y = x; x = y; return fg_Get(x, 0); } // W: a cycle proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'fg_Cycle' is declared to return thread-local data of the thread its arguments name{{.*}}
}
