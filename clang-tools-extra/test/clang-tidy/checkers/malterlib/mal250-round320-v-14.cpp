// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-14: rvalue-qualified member with a const & twin, called on an rvalue of the member. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CJson { CJson f_Steal() &&; CJson f_Steal() const &; int f_Read() const; };
struct CA : CActor
{
	void f_X()
	{
		auto J = fg_Move(mp_V).f_Steal(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_V' is declared to change only while its object is made ({{.*}}
		(void)J;
		auto K = mp_V.f_Steal(); // C (lvalue: const & selected)
		(void)K;
	}
	DMibSetInConstructor CJson mp_V;
};
