// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-44 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	void f_InPlace()
	{
		[p = &mp_Value] { *p = 2; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_Local()
	{
		auto f = [p = &mp_Value] { *p = 2; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		f();
	}
	void f_Ref()
	{
		[&r = mp_Value] { r = 2; }(); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	int f_Read()
	{
		return [p = &mp_Value] { return *p; }(); // C read
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
