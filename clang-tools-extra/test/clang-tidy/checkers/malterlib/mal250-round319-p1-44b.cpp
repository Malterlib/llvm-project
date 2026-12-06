// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-44b (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	void f_Copy()
	{
		auto p = &mp_Value;
		[p] { *p = 2; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_Mutable()
	{
		[p = &mp_Value]() mutable { *p = 2; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_Typed()
	{
		[p = static_cast<int *>(&mp_Value)] { *p = 2; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_RefPtr()
	{
		[&p = mp_pValue] { *p = 2; }(); // C not member
	}
	DMibSetInConstructor int mp_Value = 0;
	int *mp_pValue = nullptr;
};
