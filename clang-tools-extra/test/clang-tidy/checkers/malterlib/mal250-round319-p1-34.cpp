// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-34 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CInner
{
	CInner();
	CInner(CInner const &) = default;
	CInner(CInner &&) = default;
	CInner &operator = (CInner const &) = default;
	CInner &operator = (CInner &&_Other) { return *this; }
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct COuter
{
	CInner m_Inner;
};
struct CPlain
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct COuterPlain
{
	CPlain m_Inner;
};
struct CA : CActor
{
	void f_Copy(COuter const &_Other)
	{
		mp_Outer = _Other; // W (audit of the differential) (restored after the audit of the differential) copy-assign selects inner defaulted copy
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	void f_MoveFrom()
	{
		COuter Taken(fg_Move(mp_Outer)); // W inner defaulted move ctor
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	void f_Control(COuterPlain const &_Other)
	{
		mp_Plain = _Other; // W (audit of the differential) (restored after the audit of the differential) control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	COuter mp_Outer;
	COuterPlain mp_Plain;
};
