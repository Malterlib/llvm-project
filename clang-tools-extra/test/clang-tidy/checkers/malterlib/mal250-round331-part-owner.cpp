// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, stable finding 2: in list E a copy or move construction is
// looked through only for an iterator or a handle; DMibReturnsPart on a
// function returning a declared owner by value is a misuse at the
// declaration (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
using NMib::fg_Move;
using NMib::NContainer::TCVector;
struct CState
{
	DMibReturnsPart() TCVector<int *> f_Copy() { return mp_Vectors[0]; } // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_Copy' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'TCVector<int *>', an owner by value, a new object and not a part{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'f_Copy' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() TCVector<int *> f_Move() { return fg_Move(mp_Vector); } // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_Move' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'TCVector<int *>', an owner by value, a new object and not a part{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'f_Move' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	TCVector<TCVector<int *>> mp_Vectors;
	TCVector<int *> mp_Vector;
};
