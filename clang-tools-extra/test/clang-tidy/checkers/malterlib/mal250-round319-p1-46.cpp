// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-46 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CBox
{
	int const *f_Get() const { return [*this] { return &m_V[0]; }(); }
	int const *f_GetRef() const { return [this] { return &m_V[0]; }(); }
	DMibReturnsPart() int const *f_GetPart() const { return &m_V[0]; }
	TCVector<int> m_V;
};
struct CA : CActor
{
	TCFuture<int> f_StarThis()
	{
		auto p = mp_Box.f_Get();
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_This()
	{
		auto p = mp_Box.f_GetRef();
		co_await fg_Suspend();
		co_return *p; // W (VERIFY-GRAMMAR E: what a call gives is told by its declaration, not its body)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Part()
	{
		auto p = mp_Box.f_GetPart();
		co_await fg_Suspend();
		co_return *p; // C declared to give a part of the object it is called on
	}
	DMibSetInConstructor CBox mp_Box;
};
