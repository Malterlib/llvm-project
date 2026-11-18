// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-41 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct COther
{
	static int move(int &_Value) { return ++_Value; }
	static int fg_Move(int &_Value) { return ++_Value; }
	static int forward(int &_Value) { return ++_Value; }
};
namespace NOther
{
	inline int move(int &_Value) { return ++_Value; }
}
int fg_Bump(int &_Value) { return ++_Value; }
struct CA : CActor
{
	void f_Moves()
	{
		(void)COther::move(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		(void)COther::fg_Move(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		(void)COther::forward(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		(void)NOther::move(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		(void)fg_Bump(mp_Value); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
