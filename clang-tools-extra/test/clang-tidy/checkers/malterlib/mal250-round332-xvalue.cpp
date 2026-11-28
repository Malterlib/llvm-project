// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 332, stable findings 1 and 2: in list A, M as an xvalue is reported
// wherever it appears and whatever it is given to (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
using NMib::fg_Move;
struct CValue { int m_Value = 0; };
struct CByValue
{
	struct promise_type
	{
		CByValue get_return_object();
		std::suspend_never initial_suspend();
		std::suspend_never final_suspend() noexcept;
		void return_value(CValue _Value);
		void unhandled_exception();
	};
};
void fg_TakeConst(CValue const &_Value);
struct CApp : CActor
{
	void f_Take(CValue _Value);
	void f_TakeRef(CValue const &_Value);
	CByValue f_Return()
	{
		co_return fg_Move(mp_Fixed); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Fixed' is declared to change only while its object is made{{.*}}
	}
	void f_Calls(TCActor<CApp> _Other)
	{
		_Other(&CApp::f_Take, fg_Move(mp_Fixed)); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Fixed' is declared to change only while its object is made{{.*}}
		_Other(&CApp::f_TakeRef, static_cast<CValue &&>(mp_Fixed)); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Fixed' is declared to change only while its object is made{{.*}}
		fg_TakeConst(fg_Move(mp_Fixed)); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Fixed' is declared to change only while its object is made{{.*}}
		_Other(&CApp::f_Take, mp_Fixed); // C a copy
		fg_TakeConst(mp_Fixed); // C
	}
	DMibSetInConstructor CValue mp_Fixed;
};
