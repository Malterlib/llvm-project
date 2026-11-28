// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, static-storage findings 1 and 2: one function tells which
// declaration a name stands for at a use, walking every lambda between them
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
void fg_Take(DMibStaticStorage int const *_p);
void fg_TakeRef(DMibStaticStorage int const &_r);
// 1: a by-copy capture of a reference is the closure's own copy.
void fg_References(DMibStaticStorage int const &_rStatic)
{
	[_rStatic] { fg_TakeRef(_rStatic); }(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_r' is declared to refer to what has static storage{{.*}}
	[_rStatic] { fg_Take(&_rStatic); }(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_p' is declared to point to what has static storage{{.*}}
	[&_rStatic] { fg_TakeRef(_rStatic); }(); // C by reference, the declaration
}
// 2: a nested lambda inside a mutable one, and a local reference to the copy.
void fg_Nested(DMibStaticStorage int const *_pStatic)
{
	int Local = 0;
	[_pStatic, &Local]() mutable
	{
		_pStatic = &Local;
		[_pStatic] { fg_Take(_pStatic); }(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_p' is declared to point to what has static storage{{.*}}
		[&] { fg_Take(_pStatic); }(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to what has static storage{{.*}}
		int const *const &rAlias = _pStatic;
		fg_Take(rAlias); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage{{.*}}
	}();
	[_pStatic] { fg_Take(_pStatic); }(); // C not mutable, the declaration
}
