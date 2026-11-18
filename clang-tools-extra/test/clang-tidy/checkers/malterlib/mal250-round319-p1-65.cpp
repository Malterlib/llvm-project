// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-65 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	CA()
	{
		auto *pSelf = &*this;
		pSelf->mp_Value = 1; // C
		auto *p = this;
		auto *q = p;
		q->mp_Value = 4; // C
		auto *r = this;
		r->mp_Value = 5; // C control
		auto &Self = *this;
		Self.mp_Value = 6; // C control
	}
	DMibSetInConstructor int mp_Value = 0;
};
