// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, stable-members finding 2: the hidden iterators of a range-for
// are stepped by the loop alone; the credit for a loop over a stable range
// (RULES 1) is asked for them before "stepped, so it proves nothing", of
// class iterators as of pointers (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR337
{
	template <typename T> struct TCVector
	{
		struct CIterator
		{
			T &operator * () const;
			T *operator -> () const;
			CIterator &operator ++ ();
			bool operator != (CIterator const &) const;
		};
		T &operator [] (int);
		T const &operator [] (int) const;
		CIterator begin();
		CIterator begin() const;
		CIterator end();
		CIterator end() const;
	};
}
namespace NR337Pointer { template <typename T> struct TCVector { T *begin(); T const *begin() const; T *end(); T const *end() const; T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CActor
{
	TCFuture<int> f_Class()
	{
		for (auto const &Value : m_FixedClass)
		{
			co_await fg_Suspend();
			co_return Value; // C (reported by 31f22b1feb8a)
		}
		co_return 0;
	}
	TCFuture<int> f_ClassConst()
	{
		for (auto const &Value : m_ConstClass)
		{
			co_await fg_Suspend();
			co_return Value; // C (reported by 31f22b1feb8a)
		}
		co_return 0;
	}
	TCFuture<int> f_Pointer()
	{
		for (auto const &Value : m_FixedPointer)
		{
			co_await fg_Suspend();
			co_return Value; // C
		}
		co_return 0;
	}
	TCFuture<int> f_ClassPlain()
	{
		for (auto const &Value : m_PlainClass)
		{
			co_await fg_Suspend();
			co_return Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Value' refers into the data of the actor and is used after a suspension, during which oth{{.*}}
		}
		co_return 0;
	}
	TCFuture<int> f_PointerPlain()
	{
		for (auto const &Value : m_PlainPointer)
		{
			co_await fg_Suspend();
			co_return Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Value' refers into the data of the actor and is used after a suspension, during which oth{{.*}}
		}
		co_return 0;
	}
	TCFuture<int> f_Explicit()
	{
		auto It = m_FixedClass.begin();
		++It;
		co_await fg_Suspend();
		co_return *It; // W a named iterator, stepped: proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
	}
	DMibSetInConstructor NR337::TCVector<int> m_FixedClass;
	NR337::TCVector<int> const m_ConstClass;
	DMibSetInConstructor NR337Pointer::TCVector<int> m_FixedPointer;
	NR337::TCVector<int> m_PlainClass;
	NR337Pointer::TCVector<int> m_PlainPointer;
};
