// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-30: a forwarding helper's returned alias. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
template <class T> decltype(auto) fg_Get(T &&t) { return (t); }
struct CA : CActor
{
	void f_ReadOnly() { (void)fg_Get(m_I); } // W (non-const view given to an unannotated deduced parameter)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_I' is declared to change only while its object is made (D{{.*}}
	int f_Const() { return fg_Get(static_cast<int const &>(m_I)); } // C
	DMibSetInConstructor int m_I = 0;
};
