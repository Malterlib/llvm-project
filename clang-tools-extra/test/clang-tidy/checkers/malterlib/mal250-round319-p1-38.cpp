// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-38 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CInner
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CA : CActor
{
	void f_Alias(CInner const &_Other)
	{
		CInner Local;
		auto &rLocal = Local;
		rLocal = _Other; // C (audit of the differential: a local reference to the function's own object) (round 321 rewrite: A7: a local reference is not the function's own)
		Local = _Other; // C control
	}
	void f_AliasMember(CInner const &_Other)
	{
		auto &rMember = mp_Inner;
		rMember = _Other; // W (audit of the differential) (restored after the audit of the differential) control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	CInner mp_Inner;
};
