// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-43 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CResult
{
	struct promise_type
	{
		CResult get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_value(int &_Value) { m_pValue = &_Value; }
		void unhandled_exception();
		int *m_pValue = nullptr;
	};
};
struct CValueResult
{
	struct promise_type
	{
		CValueResult get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_value(int _Value);
		void unhandled_exception();
	};
};
namespace std
{
	template <typename... T> struct coroutine_traits<CResult, T...> { using promise_type = CResult::promise_type; };
	template <typename... T> struct coroutine_traits<CValueResult, T...> { using promise_type = CValueResult::promise_type; };
}
struct CA : CActor
{
	CResult f_Leak()
	{
		co_return mp_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	CValueResult f_Copy()
	{
		co_return mp_Value; // C control
	}
	int &f_Return()
	{
		return mp_Value; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	DMibSetInConstructor int mp_Value = 0;
};
