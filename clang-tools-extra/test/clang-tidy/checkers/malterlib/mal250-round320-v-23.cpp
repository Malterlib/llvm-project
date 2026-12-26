// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-23: an out-of-line = default assignment run memberwise from an enclosing defaulted one is judged in its own body. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CLate
{
	DMibSetInConstructor int m_Fixed;
	CLate &operator = (CLate const &);
};
CLate &CLate::operator = (CLate const &) = default; // W in its own body, as of one that is written (R355)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it c{{.*}}
struct CNested { CLate m_Inner; };
void fg_Missed(CNested &x, CNested const &y) { x = y; } // C
void fg_Control(CLate &x, CLate const &y) { x = y; } // C
