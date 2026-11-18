// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-47 (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Suspend();
struct CPool { int m_N = 0; };
namespace NA
{
	template <typename t_CValue, typename t_CAllocator>
	struct TCVector
	{
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CAllocator const *f_GetPool() const;
		void f_Clear();
	};
	template <typename t_CValue, typename t_CPool>
	struct TCVector2;
}
namespace NB
{
	// A policy whose parameter name doesn't say so.
	template <typename t_CValue, typename t_CPool>
	struct TCVector
	{
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CPool const *f_GetPool() const;
		void f_Clear();
	};
}
struct CA : CActor
{
	TCFuture<int> f_Pool()
	{
		auto p = mp_Fixed.f_GetPool();
		co_await fg_Suspend();
		co_return p->m_N; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Pool2()
	{
		auto p = mp_Fixed2.f_GetPool();
		co_await fg_Suspend();
		co_return p->m_N; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Entry()
	{
		auto p = &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C control
	}
	TCFuture<int> f_PoolLive()
	{
		auto p = mp_Live.f_GetPool();
		co_await fg_Suspend();
		co_return p->m_N; // W control live
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	NA::TCVector<int, CPool> const mp_Fixed;
	NA::TCVector<int, CPool> mp_Live;
	NB::TCVector<int, CPool> const mp_Fixed2;
};
