// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-46 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CBox
{
	int const *f_Get() const { return [*this] { return &m_V[0]; }(); }
	int const *f_GetRef() const { return [this] { return &m_V[0]; }(); }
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
		co_return *p; // C control
	}
	DMibSetInConstructor CBox mp_Box;
};
