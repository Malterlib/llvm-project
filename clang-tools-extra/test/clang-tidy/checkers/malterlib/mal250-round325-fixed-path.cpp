// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, VERIFY-GRAMMAR A7: a DMibSetInConstructor member is credited only
// on a fixed path, every by-value member between the actor and it const or
// DMibSetInConstructor; a const member through any holder. Stable findings 1,
// 2 and 4 of round 325 (a holder replaced by an out-of-line defaulted
// assignment, by generic code, by an algorithm) are moot: such a holder isn't
// fixed, so nothing in it is credited (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR325 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T *m_pData; }; }
struct CHolder
{
	DMibSetInConstructor NR325::TCVector<int> mp_Fixed;
	NR325::TCVector<int> const mp_Const;
};
template <typename T> struct TCGenericActor : CPhaseActor
{
	TCFuture<int> f_Kept()
	{
		int const *p = &mp_State.mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W a holder that isn't fixed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	T mp_State;
};
template struct TCGenericActor<CHolder>;
struct CActor325 : CPhaseActor
{
	TCFuture<int> f_Holder()
	{
		int const *p = &mp_Holder.mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Array()
	{
		int const *p = &mp_aHolders[1].mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_FixedHolder()
	{
		int const *p = &mp_FixedHolder.mp_Fixed[0];
		int const *q = &mp_Holder.mp_Const[0];
		int const *r = &mp_Own[0];
		co_await fg_Suspend();
		co_return *p + *q + *r; // C a fixed path; a const member through any holder; the actor's own
	}
	CHolder mp_Holder;
	CHolder mp_aHolders[2];
	DMibSetInConstructor CHolder mp_FixedHolder;
	DMibSetInConstructor NR325::TCVector<int> mp_Own;
};
