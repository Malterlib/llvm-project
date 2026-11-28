// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-22: a writable proxy returned or thrown. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CView { int *m_p; void f_Set() const { *m_p = 42; } int f_Get() const { return *m_p; } };
struct CConstView { int const *m_p; };
struct CBox
{
	int m_Data;
	CView f_Values() { return {&m_Data}; }
	CConstView f_Values() const { return {&m_Data}; }
};
struct CA : CActor
{
	CView f_Return() { return mp_Box.f_Values(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	void f_Throw() { throw mp_Box.f_Values(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	void f_Direct() { mp_Box.f_Values().f_Set(); } // W (round 324: a const twin is allowed only on a declared owner) (round 321 rewrite: A5: a const member function of a handle is a read)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	CView f_Local() { auto V = mp_Box.f_Values(); return V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	DMibSetInConstructor CBox mp_Box;
};
