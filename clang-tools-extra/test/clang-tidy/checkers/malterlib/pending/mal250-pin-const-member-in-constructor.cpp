// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs

// A member that is const itself, written through a cast that takes the const away, is reported in the constructor and the
// destructor of its own class too: a change of a const object is undefined behaviour wherever it is made (N6).
#include "malterlib-actor-phase.h"
struct CMade : CActor
{
	int const m_Const = 0;
	int m_Plain = 0;
	CMade() { const_cast<int &>(m_Const) = 1; } // W [6.3.6]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
	CMade(int) { [&] { const_cast<int &>(m_Const) = 1; }(); } // W [6.3.6] in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
	CMade(char) { [&](auto &x) { const_cast<int &>(x.m_Const) = 1; }(*this); } // W [6.3.6] in a generic one
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
	CMade(long) { *const_cast<int *>(&m_Const) = 1; } // W [6.3.6] by its address
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
	CMade(short) { (int &)m_Const = 1; } // W [6.3.6] a C-style cast
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
	~CMade() { const_cast<int &>(m_Const) = 1; } // W [6.3.6]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Const{{.*}}
};
