// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-29: braced reference binding. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CBox { int m_Data; };
struct CA : CActor
{
	void f_Braced() { auto &r{mp_Box}; (void)r.m_Data; } // C
	void f_BracedWrite() { auto &r{mp_Box}; r.m_Data = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	void f_Paren() { auto &r(mp_Box); (void)r.m_Data; } // C
	DMibSetInConstructor CBox mp_Box;
};
