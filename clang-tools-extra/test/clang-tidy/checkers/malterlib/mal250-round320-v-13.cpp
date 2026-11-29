// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-13: defaulted assignment through a pointer / implicit this / Base::operator=. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CHolder { DMibSetInConstructor int m_V = 0; int m_C = 0; };
struct CDerived : CHolder
{
	CDerived &operator = (CDerived const &_Other)
	{
		CHolder::operator = (_Other); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
		return *this;
	}
	void f_Implicit(CHolder const &_O)
	{
		operator = (CDerived{}); // C (user-provided CDerived::operator=, its body verified on its own)
		this->CHolder::operator = (_O); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	}
};
void fg_Ptr(CHolder *p, CHolder const &_O)
{
	p->operator = (_O); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	p->operator = (CHolder{}); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	*p = CHolder{}; // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
}
struct CUser : CHolder
{
	void f_X(CHolder const &_O) { CHolder::operator = (_O); } // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
};
struct CPlain
{
	DMibSetInConstructor int m_V = 0;
	void f_X(CPlain const &_O) { operator = (_O); } // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
};
void fg_Ctl(CHolder &r) { r = CHolder{}; } // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
