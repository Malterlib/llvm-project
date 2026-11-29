// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, stable-members finding 3: which locals name the actor's object
// is one notion for verification and credit (localNamesThis, the
// verifier's localPath): a local reference or pointer made once from `this`
// and never assigned or stepped names it; one reassigned or stepped names
// nothing. A member inside an anonymous struct isn't credited (a stated
// limit, fails closed). Lines marked // W must warn, // C must stay clean.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR354S { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	TCFuture<int> f_Direct()
	{
		int const *p = &mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C: directly
	}
	TCFuture<int> f_Reference()
	{
		CApp &Self = *this;
		int const *p = &Self.mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C (reported by 26f5f16ff3ef): a local reference made from *this
	}
	TCFuture<int> f_Pointer()
	{
		CApp *pSelf = this;
		int const *p = &pSelf->mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C (reported by 26f5f16ff3ef): a local pointer made from this
	}
	TCFuture<int> f_Reassigned(CApp *_pOther)
	{
		CApp *pSelf = this;
		pSelf = _pOther;
		int const *p = &pSelf->mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W: reassigned
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Stepped()
	{
		CApp *pSelf = this;
		++pSelf;
		int const *p = &pSelf->mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W: stepped
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Indexed()
	{
		CApp *pSelf = this;
		int const *p = &pSelf[1].mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W: indexed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_OtherObject(CApp &_Other)
	{
		CApp &Self = _Other;
		int const *p = &Self.mp_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W: a local reference to another object
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Anonymous()
	{
		int const *p = &mp_Anon[0];
		co_await fg_Suspend();
		co_return *p; // W: a member inside an anonymous struct, a stated limit
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	DMibSetInConstructor NR354S::TCVector<int> mp_Fixed;
	struct
	{
		DMibSetInConstructor NR354S::TCVector<int> mp_Anon;
	};
};
