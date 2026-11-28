// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CBox'}}" -- -I %S/Inputs
// CBox is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 320 review finding R320-20: const twin from a base via using-declaration. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CBase { int const &f_Get() const; };
struct CBox : CBase { using CBase::f_Get; int &f_Get(); };
struct CA : CActor
{
	int f_X()
	{
		return mp_Box.f_Get(); // C
	}
	void f_Y() { mp_Box.f_Get() = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	DMibSetInConstructor CBox mp_Box;
};
