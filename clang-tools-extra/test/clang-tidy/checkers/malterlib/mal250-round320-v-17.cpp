// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-17: write to a [*this] closure's copy in the constructor. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CA
{
	CA()
	{
		[this]() { m_Fixed = 1; }(); // C
		[*this]() mutable { m_Fixed = 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	}
	DMibSetInConstructor int m_Fixed = 0;
};
struct CB
{
	CB()
	{
		[*this]() mutable { m_Fixed = 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	}
	DMibSetInConstructor int m_Fixed = 0;
};
struct CC
{
	CC()
	{
		CC Copy(*this);
		Copy.m_Fixed = 2; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	}
	CC(CC const &);
	DMibSetInConstructor int m_Fixed = 0;
};
