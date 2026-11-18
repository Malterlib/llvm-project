// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-49 (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Suspend();
namespace std
{
	template <typename t_CValue>
	struct vector
	{
		t_CValue *data();
		void clear();
	};
}
namespace NS
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue const *f_Pick(t_CValue const *_pFallback) const;
	};
}
struct CA : CActor
{
	TCFuture<int> f_Goto()
	{
		int const *p = nullptr;
		int const *r = nullptr;
		goto Set;
	Back:
		r = mp_Fixed.f_Pick(p);
		co_await fg_Suspend();
		co_return *r; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'r' refers into the data of the actor and is used after a su{{.*}}
	Set:
		p = mp_Live.data();
		goto Back;
	}
	TCFuture<int> f_Goto2()
	{
		int const *p = nullptr;
		goto Set;
	Back:
		{
			auto r = mp_Fixed.f_Pick(p);
			co_await fg_Suspend();
			co_return *r; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'r' refers into the data of the actor and is used after a su{{.*}}
		}
	Set:
		p = mp_Live.data();
		goto Back;
	}
	TCFuture<int> f_Order()
	{
		int const *p = nullptr;
		p = mp_Live.data();
		int const *r = mp_Fixed.f_Pick(p);
		co_await fg_Suspend();
		co_return *r; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'r' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Null()
	{
		int const *p = nullptr;
		int const *r = mp_Fixed.f_Pick(p);
		co_await fg_Suspend();
		co_return *r; // C control
	}
	NS::TCVector<int> const mp_Fixed;
	std::vector<int> mp_Live;
};
