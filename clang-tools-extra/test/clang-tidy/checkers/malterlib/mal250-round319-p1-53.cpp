// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-53 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	int f_Named()
	{
		auto p = &mp_Value;
		auto const f = [p] { return *p + 1; };
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return f.operator()(); // C
	}
	int f_NamedRef()
	{
		auto f = [&r = mp_Value] { return r; };
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return f.operator()(); // C
	}
	int f_NamedControl()
	{
		auto f = [&r = mp_Value] { return r; };
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return f(); // C control
	}
	DMibSetInConstructor int mp_Value = 0;
};
