// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-52 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	CA()
	{
		[&r = mp_Value] { r = 4; }.operator()(); // C in ctor, called in place
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[&r = mp_Value] { r = 4; }(); // C control
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	int f_Read()
	{
		return [p = &mp_Value] { return *p; }.operator()(); // C read
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	int f_ReadControl()
	{
		return [p = &mp_Value] { return *p; }(); // C control
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
