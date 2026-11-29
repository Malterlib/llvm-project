// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, stable-members finding 1: the object a member function is
// called on is a use like any argument: given to an explicit object
// parameter declared DMibKeepsArgument (also of an operator, also through a
// view in a local) a non-const view of M leaves the constructor and is
// reported; made const there, it doesn't (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-concurrency.h"
struct CReg
{
	void f_RegisterSelf(this CReg &_Self DMibKeepsArgument);
	void f_RegisterConst(this CReg const &_Self DMibKeepsArgument);
	void f_RegisterPlain(this CReg &_Self);
	void operator += (this CReg &_Self DMibKeepsArgument, int);
	int m_Value = 0;
};
void fg_Keep(CReg &_Reg DMibKeepsArgument);
void fg_KeepConst(CReg const &_Reg DMibKeepsArgument);
struct CApp : CActor
{
	CApp()
	{
		mp_Reg.f_RegisterSelf(); // W (not reported by bfd9062ece88)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Reg' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		CReg *p = &mp_Reg;
		p->f_RegisterSelf(); // W (not reported by bfd9062ece88): through a view in a local
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Reg' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		mp_Reg += 1; // W (not reported by bfd9062ece88): an explicit object operator
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Reg' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		mp_Reg.f_RegisterConst(); // C made const
		mp_Reg.f_RegisterPlain(); // C a change while it is made
		fg_Keep(mp_Reg); // W the argument form
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Reg' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_KeepConst(mp_Reg); // C made const
	}
	DMibSetInConstructor CReg mp_Reg;
};
