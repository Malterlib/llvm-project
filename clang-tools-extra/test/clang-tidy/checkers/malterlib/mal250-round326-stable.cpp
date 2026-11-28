// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326, stable findings 1-3 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPair { int m_First = 0; int m_Second = 0; };
namespace NR326
{
	template <typename T> struct TCVector
	{
		T &operator [] (int);
		T const &operator [] (int) const;
		T *begin();
		T *end();
		T const *begin() const;
		T const *end() const;
	};
}
// 1: a base counts like a by-value member on the path.
struct CHolder
{
	DMibSetInConstructor NR326::TCVector<int> mp_Fixed;
};
struct CFixedHolder
{
	CFixedHolder &operator = (CFixedHolder const &) = delete;
	DMibSetInConstructor NR326::TCVector<int> mp_Kept;
};
struct CActorB : CPhaseActor, CHolder, CFixedHolder
{
	TCFuture<int> f_FromBase()
	{
		int const *p = &mp_Fixed[0];
		int const *q = &mp_Kept[0];
		co_await fg_Suspend();
		co_return *p + *q; // W for p (not reported by 6d2991ef8181), and for q (round 327): only a base that is an actor class is fixed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}
	// 2: bindings of a range-for loop variable are followed.
	void f_Loop()
	{
		for (auto &[First, Second] : mp_Pairs)
			Second = 2; // W (not reported by 6d2991ef8181)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Pairs' is declared to change only while its object is ma{{.*}}
		for (auto const &[First, Second] : mp_Pairs)
			(void)Second; // C
	}
	// 3: a virtual member function declared DMibReturnsPart(Member).
	DMibReturnsPart(mp_Own) virtual int const *f_Part() const;
	TCFuture<int> f_Virtual()
	{
		int const *p = f_Part();
		co_await fg_Suspend();
		co_return *p; // C (reported by 6d2991ef8181)
	}
	DMibSetInConstructor NR326::TCVector<CPair> mp_Pairs;
	DMibSetInConstructor NR326::TCVector<int> mp_Own;
};
