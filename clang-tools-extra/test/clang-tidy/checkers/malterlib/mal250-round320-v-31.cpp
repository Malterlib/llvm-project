// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-31: nested labels / attributes in a statement expression. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CA : CActor
{
	void f_TwoLabels() { *({ one: two: &m_X; }) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_X' is declared to change only while its object is made (D{{.*}}
	void f_Attr() { *({ [[likely]] &m_X; }) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_X' is declared to change only while its object is made (D{{.*}}
	void f_OneLabel() { *({ one: &m_X; }) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_X' is declared to change only while its object is made (D{{.*}}
	int f_Read() { return *({ one: two: &m_X; }); } // C
	DMibSetInConstructor int m_X = 0;
};
