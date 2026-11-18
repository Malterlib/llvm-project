// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-16: a suspension in a nested lambda's capture initializer. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CA : CActor
{
	CA()
	{
		[this]() -> TCFuture<int>
		{
			m_Fixed = 1; // W (round 321 rewrite: A: a coroutine lambda does not count as the constructor)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
			[x = co_await fg_Suspend()] { (void)x; }();
			m_Fixed = 2; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
			co_return 0;
		}();
	}
	DMibSetInConstructor int m_Fixed = 0;
};
struct CB : CActor
{
	CB()
	{
		[this]() -> TCFuture<int>
		{
			m_Fixed = 1; // W (round 321 rewrite: A: a coroutine lambda does not count as the constructor)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
			co_await fg_Suspend();
			m_Fixed = 2; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
			co_return 0;
		}();
	}
	DMibSetInConstructor int m_Fixed = 0;
};
