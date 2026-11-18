// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-66 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	int f_Read()
	{
		auto p = &mp_Value;
		auto const *pp = &p; // W (round 321 rewrite: Tracked locals: taking its address makes the view untracked)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		return **pp;
	}
	int f_Read2()
	{
		auto p = &mp_Value;
		auto pp = &p; // W (round 321 rewrite: Tracked locals: taking its address makes the view untracked)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		return **pp;
	}
	void f_Write()
	{
		auto p = &mp_Value;
		auto pp = &p; // W control (writes through)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		**pp = 2; // C (round 321 rewrite: reported where the address is taken, above)
	}
	DMibSetInConstructor int mp_Value = 0;
};
