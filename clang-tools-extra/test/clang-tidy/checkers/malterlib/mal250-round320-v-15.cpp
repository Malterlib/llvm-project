// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-15: self-referential alias must terminate. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CHolder { DMibSetInConstructor int m_V = 0; };
void fg_X()
{
	if (false)
	{
		CHolder &Self = Self;
		Self = CHolder{1}; // C (never runs: not reported by design, as f_Discarded in actor-phase-fixed-uses.cpp)
	}
	CHolder &Self2 = Self2;
	Self2 = CHolder{1}; // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	Self2.m_V = 2; // W the alias is followed and ends
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_V' is declared to change only while its object is made (D{{.*}}
}
