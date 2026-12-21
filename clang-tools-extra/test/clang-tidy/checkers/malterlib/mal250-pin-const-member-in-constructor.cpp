// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member that is const itself, written through a cast that takes the const away, is reported in the constructor and the
// destructor of its own class too: a change of a const object is undefined behaviour wherever it is made (N6).
#include "malterlib-actor-phase.h"
struct CMade : CActor
{
	int const m_Const = 0;
	int m_Plain = 0;
	void f_Outside() { const_cast<int &>(m_Const) = 1; } // W [6.3.6]
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, but its const is cast away and it is change{{.*}}
	CMade(bool) : m_Const(1) { m_Plain = m_Const; } // C [6.3.6] initialized, and read
	CMade(int *) { const_cast<int &>(m_Plain) = 1; const_cast<int &>(static_cast<int const &>(m_Plain)) = 2; } // C [6.3.6] not const itself
};
