// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-66 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	int f_Read()
	{
		auto p = &mp_Value;
		auto const *pp = &p; // C
		return **pp;
	}
	int f_Read2()
	{
		auto p = &mp_Value;
		auto pp = &p; // C
		return **pp;
	}
	void f_Write()
	{
		auto p = &mp_Value;
		auto pp = &p; // W control (writes through)
		**pp = 2; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
