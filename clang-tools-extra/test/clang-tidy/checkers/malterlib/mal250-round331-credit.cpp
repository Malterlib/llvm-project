// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, stable finding 1: the credit gets a local's values from the one
// routine of the lists (trackedValuesAt); a local it doesn't track is
// unresolved. Each shape on a DMibSetInConstructor buffer, with its
// unannotated twin (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
int const *fg_Foreign();
struct CIterator
{
	int const *m_pAt = nullptr;
	int const &operator * () const;
	CIterator &operator ++ ();
	bool operator != (CIterator const &) const;
};
namespace NR331
{
	template <typename T> struct TCBuffer
	{
		DMibReturnsPart() CIterator f_Begin() const;
		DMibReturnsPart() T const *f_GetArray() const;
	};
}
struct CSet { CSet(int const *&_p); };
struct CRef { int const *&m_p; };
void fg_Keep(auto &&_f);
struct CApp : CPhaseActor
{
	TCFuture<int> f_MemberWrite()
	{
		CIterator It = mp_Fixed.f_Begin();
		It.m_pAt = fg_Foreign();
		co_await fg_Suspend();
		co_return *It; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_MemberWriteTwin()
	{
		CIterator It = mp_Plain.f_Begin();
		It.m_pAt = fg_Foreign();
		co_await fg_Suspend();
		co_return *It; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_InPlace()
	{
		CIterator It = mp_Fixed.f_Begin();
		[&] { It.m_pAt = fg_Foreign(); }();
		co_await fg_Suspend();
		co_return *It; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_InitCapture()
	{
		co_return co_await [It = mp_Fixed.f_Begin()]() mutable -> TCFuture<int>
			{
				It.m_pAt = fg_Foreign();
				co_await fg_Suspend();
				co_return *It; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'It' refers into the data of the actor{{.*}}
			}();
	}
	TCFuture<int> f_PointerToMember()
	{
		CIterator It = mp_Fixed.f_Begin();
		int const *CIterator::*pAt = &CIterator::m_pAt;
		It.*pAt = fg_Foreign();
		co_await fg_Suspend();
		co_return *It; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_Constructor()
	{
		int const *p = mp_Fixed.f_GetArray();
		CSet Set(p);
		co_await fg_Suspend();
		co_return *p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_Braces()
	{
		int const *p = mp_Fixed.f_GetArray();
		CRef Ref{p};
		Ref.m_p = fg_Foreign();
		co_await fg_Suspend();
		co_return *p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_Leaves()
	{
		int const *p = mp_Fixed.f_GetArray();
		fg_Keep([&p] { p = fg_Foreign(); });
		co_await fg_Suspend();
		co_return *p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor{{.*}}
	}
	TCFuture<int> f_Kept()
	{
		int const *p = mp_Fixed.f_GetArray();
		CIterator It = mp_Fixed.f_Begin();
		co_await fg_Suspend();
		co_return *p + *It; // C
	}
	DMibSetInConstructor NR331::TCBuffer<int> mp_Fixed;
	NR331::TCBuffer<int> mp_Plain;
};
