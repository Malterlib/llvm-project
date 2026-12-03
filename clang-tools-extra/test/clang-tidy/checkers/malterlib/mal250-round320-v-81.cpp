// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-81: a static data member named through an object. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
void fg_Set(int *&_p);
struct CS { DMibStaticStorage static int *ms_p; };
void fg_X(CS &Obj, CS *pObj)
{
	int Local = 0;
	Obj.ms_p = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'ms_p' is declared to point to what has static storage durat{{.*}}
	pObj->ms_p = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'ms_p' is declared to point to what has static storage durat{{.*}}
	fg_Set(Obj.ms_p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'ms_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed {{.*}}
	CS::ms_p = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'ms_p' is declared to point to what has static storage durat{{.*}}
}
