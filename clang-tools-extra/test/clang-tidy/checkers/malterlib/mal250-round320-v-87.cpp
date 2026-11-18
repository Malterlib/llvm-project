// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-87: stepping an annotated pointer. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
void fg_A(DMibStaticStorage char const *_pName)
{
	while (*_pName)
		++_pName; // C
}
void fg_B(DMibStaticStorage int const *p)
{
	p += 1; // C
	p++; // C
	--p; // C
	p -= 1; // C
	p = p + 1; // C
}
