// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-36 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CInner
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct COuter
{
	mutable CInner m_Inner;
};
struct CA : CActor
{
	void f_Assign(COuter const &_Other)
	{
		mp_Outer = _Other; // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	void f_Direct()
	{
		mp_Outer.m_Inner.m_Values.f_Clear(); // W control (direct use)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}
	COuter mp_Outer;
};
