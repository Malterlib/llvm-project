// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-19: free-function twin checked per argument. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
void fg_F(int &, int &);
void fg_F(int const &, int &);
void fg_F(int &, int const &);
void fg_G(int &, int &);
void fg_G(int const &, int const &);
struct CA : CActor
{
	void f_X()
	{
		fg_F(mp_X, mp_Y); // W (round 324: a const twin is allowed only on a declared owner) (round 321 rewrite: A4: each argument has its const twin)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_X' is declared to change only while its object is made ({{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_Y' is declared to change only while its object is made ({{.*}}
		fg_G(mp_X, mp_Y); // W (round 321 rewrite: A4: no overload const in that argument alone)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_X' is declared to change only while its object is made ({{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'mp_Y' is declared to change only while its object is made ({{.*}}
	}
	DMibSetInConstructor int mp_X = 0;
	DMibSetInConstructor int mp_Y = 0;
};
