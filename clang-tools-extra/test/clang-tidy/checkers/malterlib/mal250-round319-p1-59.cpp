// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-59 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	bool f_Compare()
	{
		auto *p = &mp_Value;
		return reinterpret_cast<__UINTPTR_TYPE__>(p) == 0; // W (round 321 rewrite: a pointer cast to an integer is not a listed use)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	bool f_CompareDirect()
	{
		return reinterpret_cast<__UINTPTR_TYPE__>(&mp_Value) == 0; // W (round 321 rewrite: a pointer cast to an integer is not a listed use)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
