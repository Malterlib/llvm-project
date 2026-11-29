// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 344, static-storage finding 3 (a false report): `__func__` and the
// other predefined function-name variables have static storage duration in
// list B's designates (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
void fg_NeedChar(DMibStaticStorage char const *_p);
void fg_Names()
{
	fg_NeedChar(__func__); // C (reported by 2d6580b4a66a)
	fg_NeedChar(__FUNCTION__); // C (reported by 2d6580b4a66a)
	fg_NeedChar(__PRETTY_FUNCTION__); // C (reported by 2d6580b4a66a)
	fg_NeedChar("Literal"); // C
	char Local[2] = {};
	fg_NeedChar(Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
