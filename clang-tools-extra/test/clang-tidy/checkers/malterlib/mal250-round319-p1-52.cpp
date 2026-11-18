// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-52 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	CA()
	{
		[&r = mp_Value] { r = 4; }.operator()(); // C in ctor, called in place
		[&r = mp_Value] { r = 4; }(); // C control
	}
	int f_Read()
	{
		return [p = &mp_Value] { return *p; }.operator()(); // C read
	}
	int f_ReadControl()
	{
		return [p = &mp_Value] { return *p; }(); // C control
	}
	DMibSetInConstructor int mp_Value = 0;
};
